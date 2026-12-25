#!/usr/bin/env python3
"""SJGAM M27 (RK3188): dump in SOLA LETTURA via loader Rockchip + analisi ADB.

  sudo python3 m27_dump.py            dump parameter/misc/kernel/boot/recovery + analisi
  sudo python3 m27_dump.py --system   aggiunge la partizione system (~768 MB)
  python3 m27_dump.py --analyze DIR   rianalizza un dump gia' fatto

Usa solo i comandi 'ld' e 'rl' di rkdeveloptool: non scrive mai sulla console.
"""
import argparse, hashlib, os, re, shutil, struct, subprocess, sys, tarfile, time, zlib
from pathlib import Path

SECTOR = 512
CHUNK = 0x8000  # settori per lettura: 16 MB
SMALL = ["misc", "kernel", "boot", "recovery"]
MAX_SMALL = 64 * 1024 * 1024


def die(msg):
    sys.exit(f"ERRORE: {msg}")


def rk(*args):
    p = subprocess.run(["rkdeveloptool", *map(str, args)], capture_output=True, text=True)
    return p.returncode, (p.stdout + p.stderr).strip()


def length_unit():
    """Il pacchetto Ubuntu/Debian (fork pine64) vuole la lunghezza in byte,
    la versione Rockchip originale in settori."""
    _, h = rk("--help")
    if "read-partition" in h:
        return SECTOR
    if "ReadLBA" in h:
        return 1
    die(f"versione di rkdeveloptool non riconosciuta:\n{h[:400]}")


def read_lba(start, count, path, unit):
    tmp = path.with_suffix(".part")
    with open(path, "wb") as dst:
        done = 0
        while done < count:
            n = min(CHUNK, count - done)
            tmp.unlink(missing_ok=True)
            rc, out = rk("rl", hex(start + done), n * unit, tmp)
            size = tmp.stat().st_size if tmp.exists() else 0
            if rc != 0 or size != n * SECTOR:
                die(f"lettura LBA {start + done:#x} fallita (rc={rc}, {size}/{n * SECTOR} byte)\n{out[-400:]}")
            dst.write(tmp.read_bytes())
            done += n
            if count > CHUNK:
                print(f"\r  {done * 100 // count:3}%", end="", flush=True)
    if count > CHUNK:
        print("\r", end="")
    tmp.unlink(missing_ok=True)


def sha(path):
    h = hashlib.sha256()
    with open(path, "rb") as f:
        while b := f.read(1 << 20):
            h.update(b)
    return h.hexdigest()


def fill_byte(path):
    """Ritorna 0xCC/0xFF/0x00 se il file e' tutto riempito con quel byte."""
    seen = set()
    with open(path, "rb") as f:
        while b := f.read(1 << 20):
            seen |= set(b)
            if len(seen) > 1:
                return None
    return seen.pop() if seen else None


def parse_parameter(raw):
    i = raw.find(b"PARM")
    if i < 0:
        die("magic PARM non trovato: layout diverso da quello noto, mi fermo.")
    n = struct.unpack_from("<I", raw, i + 4)[0]
    text = raw[i + 8:i + 8 + n].decode("latin-1")
    m = re.search(r"mtdparts=[^:\s]+:(\S+)", text)
    if not m:
        die("mtdparts assente nel parameter.")
    parts = {}
    for size, off, name in re.findall(r"(-|0x[0-9a-fA-F]+)@(0x[0-9a-fA-F]+)\(([^):]+)[^)]*\)", m[1]):
        parts[name] = (int(off, 16), None if size == "-" else int(size, 16))
    return text, parts


def dump(out, with_system):
    if not shutil.which("rkdeveloptool"):
        die("manca rkdeveloptool: sudo apt install rkdeveloptool")
    _, ld = rk("ld")
    print(ld)
    devs = [l for l in ld.splitlines() if "Vid=" in l]
    if len(devs) != 1:
        die(f"attesa 1 console in modalita' loader, trovate {len(devs)}")
    if "vid=0x2207" not in devs[0].lower() or "pid=0x310b" not in devs[0].lower():
        die("il dispositivo non e' un RK3188 (2207:310b): mi fermo.")
    if "loader" not in devs[0].lower():
        die("console non in modalita' Loader (forse Maskrom): mi fermo.")

    unit = length_unit()
    out.mkdir(parents=True)
    param = out / "parameter.img"
    read_lba(0, 0x20, param, unit)
    text, parts = parse_parameter(param.read_bytes())
    (out / "parameter.txt").write_text(text)
    print("\nPartizioni:")
    for n, (o, s) in parts.items():
        print(f"  {n:10} offset {o:#09x}  settori {'resto' if s is None else hex(s)}")

    for name in SMALL + (["system"] if with_system else []):
        if name not in parts or parts[name][1] is None:
            print(f"! {name}: assente, salto")
            continue
        off, size = parts[name]
        if name != "system" and size * SECTOR > MAX_SMALL:
            die(f"{name}: dimensione inattesa ({size * SECTOR >> 20} MB)")
        f, chk = out / f"{name}.img", out / f"{name}.check"
        print(f"\nLeggo {name} ({size * SECTOR / 1048576:.1f} MB) due volte...")
        read_lba(off, size, f, unit)
        read_lba(off, size, chk, unit)
        same = sha(f) == sha(chk)
        chk.unlink()
        if not same:
            die(f"{name}: le due letture differiscono. Cambia cavo/porta e riprova.")
        fb = fill_byte(f)
        if fb == 0xCC or (fb is not None and name in ("kernel", "boot")):
            die(f"{name}: letti solo byte {fb:#04x}, il loader non restituisce dati veri.")
        print(f"  OK {sha(f)}")

    with open(out / "SHA256SUMS", "w") as s:
        for f in sorted(out.glob("*.img")):
            s.write(f"{sha(f)}  {f.name}\n")


def gunzip_at(data, i):
    d = zlib.decompressobj(31)
    try:
        return d.decompress(data[i:])
    except zlib.error:
        return None


def unwrap(data):
    if data[:4] in (b"KRNL", b"PARM"):
        n = struct.unpack_from("<I", data, 4)[0]
        return data[8:8 + n]
    return data


def split_android(data):
    ks, _, rs, _, _, _, _, page = struct.unpack_from("<8I", data, 8)
    if page not in (2048, 4096, 8192, 16384):
        return None, None
    r = page + (ks + page - 1) // page * page
    return data[page:page + ks], data[r:r + rs]


def cpio_files(data):
    files, i = {}, 0
    while data[i:i + 6] in (b"070701", b"070702"):
        h = [int(data[i + 6 + 8 * k:i + 14 + 8 * k], 16) for k in range(13)]
        size, nlen = h[6], h[11]
        name = data[i + 110:i + 110 + nlen - 1].decode("latin-1")
        b = (i + 110 + nlen + 3) & ~3
        if name == "TRAILER!!!":
            break
        files[name.lstrip("./")] = data[b:b + size]
        i = (b + size + 3) & ~3
    return files


def kernel_info(k):
    k = unwrap(k)
    bodies = [k]
    i = k.find(b"\x1f\x8b\x08")
    while 0 <= i < 0x20000:
        if u := gunzip_at(k, i):
            bodies.append(u)
        i = k.find(b"\x1f\x8b\x08", i + 1)
    for b in bodies:
        if m := re.search(rb"Linux version [ -~]+", b):
            hits = [s.decode() for s in (b"android_usb", b"android_adb", b"f_adb") if s in b]
            return m[0].decode(), hits
    return None, None


def show_ramdisk(rd):
    rd = unwrap(rd)
    if rd[:2] == b"\x1f\x8b":
        rd = gunzip_at(rd, 0) or b""
    files = cpio_files(rd)
    if not files:
        print("  ramdisk: formato non riconosciuto")
        return None
    adbd = len(files.get("sbin/adbd", b""))
    print(f"  /sbin/adbd: {f'{adbd} byte' if adbd else 'ASSENTE o vuoto'}")
    for l in files.get("default.prop", b"").decode("latin-1").splitlines():
        if re.match(r"(ro\.secure|ro\.adb\.secure|ro\.debuggable|persist\.sys\.usb\.config)=", l):
            print(f"  {l}")
    svc = [n for n, d in files.items() if n.endswith(".rc") and b"service adbd" in d]
    print(f"  servizio adbd in: {', '.join(svc) or 'nessun .rc'}")
    return bool(adbd)


def show_kernel(k):
    ver, hits = kernel_info(k)
    if ver is None:
        print("  kernel: versione non leggibile (compressione non gestita)")
        return None
    print(f"  {ver}\n  gadget ADB: {', '.join(hits) if hits else 'ASSENTE'}")
    return bool(hits)


def analyze(d):
    res = {}
    print("\n=== ANALISI ===")
    for name in ("kernel", "boot", "recovery"):
        f = d / f"{name}.img"
        if not f.exists():
            continue
        print(f"[{name}]")
        data = f.read_bytes()
        if data[:8] == b"ANDROID!":
            k, r = split_android(data)
            if k is None:
                print("  header ANDROID! non valido")
                continue
            res[name + "_k"], res[name + "_adbd"] = show_kernel(k), show_ramdisk(r)
        elif name == "kernel":
            res["kernel_k"] = show_kernel(data)
        else:
            res[name + "_adbd"] = show_ramdisk(data)
    print("\n=== STRADA ===")
    kern = res.get("boot_k") if res.get("boot_k") is not None else res.get("kernel_k")
    if kern:
        print("A: il kernel supporta gia' ADB, basta modificare il ramdisk di boot.")
    elif kern is None:
        print("Da valutare a mano: kernel non analizzabile.")
    elif res.get("recovery_k"):
        print("B: kernel senza ADB, ma quello del recovery ce l'ha: si puo' provare quello.")
    else:
        print("C: nessun kernel con ADB, va ricompilato.")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--system", action="store_true")
    ap.add_argument("--analyze", metavar="DIR", type=Path)
    a = ap.parse_args()
    if a.analyze:
        return analyze(a.analyze)
    out = Path(time.strftime("m27_dump_%Y%m%d_%H%M%S"))
    dump(out, a.system)
    analyze(out)
    tar = Path(f"{out}.tar.xz")
    with tarfile.open(tar, "w:xz") as t:
        for f in sorted(out.iterdir()):
            if f.name != "system.img":
                t.add(f, f"{out.name}/{f.name}")
    if uid := os.environ.get("SUDO_UID"):
        for p in [out, tar, *out.iterdir()]:
            os.chown(p, int(uid), int(os.environ["SUDO_GID"]))
    print(f"\nBackup: {out}/\nDa inviare: {tar} ({tar.stat().st_size / 1048576:.1f} MB)")


if __name__ == "__main__":
    main()
