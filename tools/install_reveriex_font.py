"""Install the optional Reveriex font from a checkout or a sibling download."""

import argparse
import hashlib
import os
from pathlib import Path
import tarfile
import tempfile


FONT = "ChillDuanHeiSong-Ext.otf"
SHA256 = "9645152165ca8e15c1dc426a6d2fc2268aca7c8f734b31a439653d12728a2c17"


def font_data():
    here = Path(__file__).resolve().parent
    for folder in (here, here.parent / "assets" / "fonts"):
        source = folder / FONT
        archive = source.with_suffix(".tar.xz")
        if source.is_file():
            data = source.read_bytes()
        elif archive.is_file():
            with tarfile.open(archive, "r:xz") as package:
                member = package.getmember(FONT)
                if not member.isfile() or member.size != 14471076:
                    raise ValueError("字体包内容异常")
                data = package.extractfile(member).read()
        else:
            continue
        if hashlib.sha256(data).hexdigest() != SHA256:
            raise ValueError("源字体校验失败，请重新下载")
        return data
    raise FileNotFoundError("请将字体包或解压出的 OTF 放在脚本旁边")


def verify(path):
    digest = hashlib.sha256()
    with path.open("rb") as stream:
        for chunk in iter(lambda: stream.read(1024 * 1024), b""):
            digest.update(chunk)
    if digest.hexdigest() != SHA256:
        raise ValueError(f"SHA-256 不匹配，请检查文件或重新下载：{path}")


def install(card):
    card = card.resolve(strict=True)
    if not card.is_dir() or not os.path.ismount(str(card)) or card == Path(Path.home().anchor):
        raise ValueError("请指定已挂载的 TF 卡根目录，例如 E:\\ 或 /Volumes/PICO")
    folder = card / "piconano" / "fonts"
    if folder.resolve() != folder:
        raise ValueError("字体目录包含链接，请检查 TF 卡路径")
    target = folder / FONT
    if target.is_symlink():
        raise ValueError("目标文件是链接，请检查 TF 卡")
    if target.exists():
        verify(target)
        print(f"已安装，校验通过：{target}")
        return

    data = font_data()
    folder.mkdir(parents=True, exist_ok=True)
    output = tempfile.NamedTemporaryFile(dir=folder, delete=False)
    temp = Path(output.name)
    try:
        with output:
            output.write(data)
            output.flush()
            os.fsync(output.fileno())
        verify(temp)
        temp.replace(target)
        verify(target)
    finally:
        if temp.exists():
            temp.unlink()
    print(f"安装成功，校验通过：{target}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("card", type=Path, help="TF 卡根目录")
    args = parser.parse_args()
    try:
        install(args.card)
    except (OSError, ValueError, tarfile.TarError, KeyError, EOFError) as error:
        parser.exit(1, f"安装停止：{error}\n")
