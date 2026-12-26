#!/usr/bin/env python3
"""SJGAM M27: aggiunge /system/etc/install-recovery.sh (eseguito da init come root).

  python3 m27_patch.py build DIR          crea system_patched.img dal backup (console non toccata)
  sudo python3 m27_patch.py write DIR     scrive sulla console solo i blocchi cambiati
  sudo python3 m27_patch.py restore DIR   rimette i blocchi originali

DIR e' la cartella m27_dump_* fatta con --system. m27_dump.py deve stare accanto a questo file.
"""
import argparse, shutil, subprocess, sys, tempfile
from pathlib import Path

try:
    from m27_dump import SECTOR, die, length_unit, parse_parameter, read_lba, rk, sha
except ImportError:
    sys.exit("ERRORE: serve la versione aggiornata di m27_dump.py nella stessa cartella.")

BLOCK = 4096
MAX_CHANGED = 4 * 1024 * 1024
TARGET = "/etc/install-recovery.sh"

HOOK = r"""#!/system/bin/sh
# Linux Retro Gaming Console per SJGAM M27: avvio diretto, poi lo script sulla microSD.
A=/data/local/m27/m27_avvio.sh
SD=/mnt/external_sd
[ -f $A ] && sh $A
i=0
while [ $i -lt 120 ]; do
  if grep -q " $SD " /proc/mounts; then
    [ -f $SD/m27_boot.sh ] && sh $SD/m27_boot.sh > $SD/m27_boot.log 2>&1
    exit 0
  fi
  sleep 5
  i=$((i+1))
done
"""


def run(*cmd, ok=(0,)):
    p = subprocess.run([str(c) for c in cmd], capture_output=True, text=True)
    if p.returncode not in ok:
        die(f"{' '.join(map(str, cmd))}\n{(p.stdout + p.stderr).strip()[-800:]}")
    return p.stdout + p.stderr


def files(d):
    o, n = d / "system.img", d / "system_patched.img"
    if not o.exists():
        die(f"manca {o}: serve un backup fatto con --system")
    want = [l.split()[0] for l in (d / "SHA256SUMS").read_text().splitlines() if l.endswith("  system.img")]
    if want != [sha(o)]:
        die("system.img non corrisponde a SHA256SUMS: backup alterato.")
    return o, n


def ranges(o, n):
    """Intervalli (offset, lunghezza) di blocchi diversi tra i due file."""
    if o.stat().st_size != n.stat().st_size:
        die("dimensioni diverse tra originale e modificato.")
    out, off = [], 0
    with open(o, "rb") as a, open(n, "rb") as b:
        while x := a.read(BLOCK):
            if x != b.read(BLOCK):
                if out and sum(out[-1]) == off:
                    out[-1] = (out[-1][0], out[-1][1] + len(x))
                else:
                    out.append((off, len(x)))
            off += len(x)
    if not out:
        die("nessuna differenza: niente da scrivere.")
    if sum(l for _, l in out) > MAX_CHANGED:
        die("troppi blocchi cambiati, mi fermo.")
    return out


def debugfs(img, cmd, write=False):
    return run("debugfs", *(["-w"] if write else []), "-R", cmd, img)


def build(d):
    for t in ("debugfs", "e2fsck"):
        if not shutil.which(t):
            die(f"manca {t}: sudo apt install e2fsprogs")
    o, n = files(d)
    run("e2fsck", "-fn", o)
    if "File not found" not in debugfs(o, f"stat {TARGET}"):
        die(f"{TARGET} esiste gia': non lo sovrascrivo.")
    shutil.copyfile(o, n)
    with tempfile.TemporaryDirectory() as t:
        h = Path(t) / "hook"
        h.write_text(HOOK, newline="\n")
        debugfs(n, f"write {h} {TARGET}", True)
        for k, v in (("mode", "0100755"), ("uid", "0"), ("gid", "0")):
            debugfs(n, f"set_inode_field {TARGET} {k} {v}", True)
        back = Path(t) / "back"
        debugfs(n, f"dump {TARGET} {back}")
        if back.read_text() != HOOK:
            die("rilettura del file aggiunto non corretta.")
    st = debugfs(n, f"stat {TARGET}")
    if "Mode:  0755" not in st:
        die(f"permessi non corretti:\n{st}")
    run("e2fsck", "-fn", n)
    r = ranges(o, n)
    print(f"OK: {n}\nFilesystem verificato. Da scrivere: {sum(l for _, l in r) // 1024} KB in {len(r)} punti.")


def flash(d, restore):
    o, n = files(d)
    if not n.exists():
        die("manca system_patched.img: esegui prima 'build'.")
    r = ranges(o, n)
    src, other = (o, n) if restore else (n, o)
    _, ld = rk("ld")
    print(ld)
    devs = [l.lower() for l in ld.splitlines() if "Vid=" in l]
    if len(devs) != 1 or "pid=0x310b" not in devs[0] or "loader" not in devs[0]:
        die("serve una sola console RK3188 in modalita' Loader.")
    unit = length_unit()
    param = (d / "parameter.img").read_bytes()
    _, parts = parse_parameter(param)
    start, size = parts["system"]
    if size * SECTOR != o.stat().st_size:
        die("la partizione system non ha la dimensione del backup.")

    with tempfile.TemporaryDirectory() as t:
        tmp = Path(t) / "x.img"

        def device(lba, length):
            read_lba(lba, length // SECTOR, tmp, unit)
            return tmp.read_bytes()

        def part(path, off, length):
            with open(path, "rb") as f:
                f.seek(off)
                return f.read(length)

        if device(0, len(param)) != param:
            die("il parameter della console e' diverso dal backup: non scrivo.")
        for off, length in r:
            cur = device(start + off // SECTOR, length)
            # In restore accetta anche blocchi scritti a meta'
            if cur not in (part(o, off, length), part(n, off, length)) and not restore:
                die(f"blocco {off:#x} diverso dal backup: rifai il dump. Non ho scritto nulla.")

        what = "RIPRISTINARE i blocchi originali di" if restore else "MODIFICARE"
        print(f"\nSto per {what} system: {sum(l for _, l in r) // 1024} KB in {len(r)} punti.")
        if input("Scrivi SI per continuare: ").strip() != "SI":
            die("annullato, non ho scritto nulla.")
        w = Path(t) / "w.img"
        for off, length in r:
            data = part(src, off, length)
            w.write_bytes(data)
            rc, out = rk("wl", hex(start + off // SECTOR), w)
            if rc != 0 or device(start + off // SECTOR, length) != data:
                die(f"scrittura a {off:#x} non verificata. NON spegnere: rilancia lo stesso comando.\n{out[-400:]}")
            print(f"  {off:#011x} {length // 1024:4} KB OK")
    print("\nFatto e riletto. Riavvia con: sudo rkdeveloptool rd")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("cmd", choices=["build", "write", "restore"])
    ap.add_argument("dir", type=Path)
    a = ap.parse_args()
    build(a.dir) if a.cmd == "build" else flash(a.dir, a.cmd == "restore")


if __name__ == "__main__":
    main()
