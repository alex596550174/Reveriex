"""Generate an external OFL fallback from the original ChillDuanHeiSong Pro Regular OTF."""
import argparse, hashlib, unicodedata
from pathlib import Path
from fontTools import subset
from fontTools.ttLib import TTFont

fonts = Path(__file__).resolve().parents[1] / 'assets/fonts'
def codes(name):
    return set(TTFont(fonts / name).getBestCmap())

def build(src, dst):
    resident = codes('reverie-default.ttf')
    latin = codes('NotoSerif-Medium-subset.ttf')
    font = TTFont(src, recalcTimestamp=False)
    mapping = font.getBestCmap()
    han = {cp for cp in mapping if unicodedata.name(chr(cp), '').startswith(('CJK UNIFIED IDEOGRAPH-', 'CJK COMPATIBILITY IDEOGRAPH-'))}
    # Keep the original empty glyphs. Narrow spaces already in the resident face
    # retain their precise widths. Supply safe aliases when a different UI is used.
    spaces = {32,160,0x1680,*range(0x2000,0x200b),0x202f,0x205f,0x3000}
    for table in font['cmap'].tables:
        if table.isUnicode() and table.format in (4,12):
            for cp in spaces:
                alias = 0x2003 if cp in (0x2001,0x2003,0x3000) else 0x2002 if cp in (0x1680,0x2000,0x2002,0x2007) else 32
                table.cmap[cp] = mapping[alias]
    # Preserve symbols, radicals, kana and non-BMP numbers used in book notes.
    extra = {cp for cp in mapping if not unicodedata.name(chr(cp), '').startswith('HANGUL ')}
    keep = ((extra | han) & set(font.getBestCmap()) - resident - latin) | spaces
    opts = subset.Options()
    opts.hinting = False
    opts.layout_features = []
    opts.drop_tables += ['GSUB','GPOS','GDEF','BASE','vhea','vmtx','VORG']
    sub = subset.Subsetter(opts)
    sub.populate(unicodes=keep)
    sub.subset(font)
    name = 'Reveriex Han Extension'
    ps = name.replace(' ', '')
    for record in font['name'].names:
        value = {1:name,2:'Regular',3:'1.000;REVX;'+ps,4:name,6:ps,16:name,17:'Regular'}.get(record.nameID)
        if value:
            record.string = value.encode(record.getEncoding())
    cff = font['CFF '].cff
    cff.fontNames = [ps]
    top = cff.topDictIndex[0]
    top.FamilyName = top.FullName = name
    for i, fd in enumerate(top.FDArray):
        fd.FontName = ps + '-' + str(i)
    dst.parent.mkdir(parents=True,exist_ok=True)
    font.save(dst)
    result = TTFont(dst)
    actual = set(result.getBestCmap())
    assert actual == keep
    assert not (han - resident - actual)
    print(len(actual), 'codepoints,',dst.stat().st_size,'bytes',hashlib.sha256(dst.read_bytes()).hexdigest())
if __name__ == '__main__':
    p = argparse.ArgumentParser()
    p.add_argument('original',type=Path)
    p.add_argument('output',type=Path)
    args = p.parse_args()
    if args.original.resolve() == args.output.resolve() or args.output.exists():
        p.error('Choose a new destination')
    build(args.original,args.output)
