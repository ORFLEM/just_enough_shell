#!/usr/bin/env python3
"""Package generated Telegram colors and a matching solid wallpaper."""
import argparse, os, re, struct, tempfile, zipfile, zlib
from pathlib import Path

def png(rgb,width=1920,height=1080):
    def chunk(tag,data):
        return struct.pack(">I",len(data))+tag+data+struct.pack(">I",zlib.crc32(tag+data))
    return (b"\x89PNG\r\n\x1a\n"+chunk(b"IHDR",struct.pack(">IIBBBBB",width,height,8,2,0,0,0))+
            chunk(b"IDAT",zlib.compress((b"\x00"+rgb*width)*height,6))+chunk(b"IEND",b""))

def main():
    parser=argparse.ArgumentParser()
    parser.add_argument("--output",type=Path)
    args=parser.parse_args()
    source=Path(os.environ["JES_THEME_FILE"])
    dest=args.output.expanduser() if args.output else source.with_name("matugen.tdesktop-theme")
    if source.resolve()==dest.resolve() or dest.is_symlink() or dest.suffix!=".tdesktop-theme":
        parser.error("output must be a separate regular .tdesktop-theme file")
    colors=source.read_bytes()
    color=re.search(rb"^\s*windowBg\s*:\s*#([0-9a-fA-F]{6})\s*;",colors,re.M)
    if not color: parser.error("colors must declare a six-digit windowBg")
    dest.parent.mkdir(parents=True,exist_ok=True)
    fd,tmp=tempfile.mkstemp(prefix="."+dest.name+".",dir=dest.parent)
    os.close(fd)
    try:
        with zipfile.ZipFile(tmp,"w",compression=zipfile.ZIP_DEFLATED) as z:
            z.writestr("colors.tdesktop-theme",colors)
            z.writestr("background.png",png(bytes.fromhex(color[1].decode("ascii"))))
        os.replace(tmp,dest)
    finally:
        if os.path.exists(tmp): os.unlink(tmp)

if __name__=="__main__":
    main()
