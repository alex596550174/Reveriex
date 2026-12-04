"""将混合装帧原型和稀疏书架底图打包为 4bpp。 / Pack the mixed-binding prototype and sparse shelf plates in native 4bpp."""
from pathlib import Path
from PIL import Image, ImageChops, ImageDraw, ImageFilter

ROOT = Path(__file__).resolve().parent
source = Image.open(ROOT / "mixed-bindings-prototype.png").convert("L")
assert source.size == (1176, 1337)
W, H = 684, 778
PLATE_H, HEADROOM = 62, 14
native = source.resize((W, H), Image.Resampling.LANCZOS)
matrix = (0, 8, 2, 10, 12, 4, 14, 6, 3, 11, 1, 9, 15, 7, 13, 5)


def native_y(y):
    return (y * H + 668) // 1337


def pack(image, origin=0):
    packed = bytearray()
    for y in range(image.height):
        for x in range(0, image.width, 2):
            pair = 0
            for half in (0, 1):
                gray = image.getpixel((x + half, y))
                dither = (matrix[((y + origin) % 4) * 4 + (x + half) % 4] - 7.5) * 0.68
                pair |= min(15, max(0, round((gray + dither) / 17))) << (half * 4)
            packed.append(pair)
    return packed


# 搁板几何取自原型，收集每册两侧和书顶，用于空书位旁的独立轮廓。
# Board landmarks and book edges from the prototype isolate silhouettes beside vacant slots.
tiers = [
    (0, 400, 384, 405, 425, [(65,155,63),(158,245,61),(248,329,50),(340,570,79),(578,672,63),(674,762,51),(766,845,63),(852,930,62),(933,1023,57),(1027,1110,62)]),
    (474, 831, 815, 836, 856, [(61,151,501),(154,242,507),(246,334,500),(338,419,506),(422,504,512),(507,595,502),(599,837,518),(846,936,503),(941,1020,511),(1023,1111,503)]),
    (903, 1252, 1230, 1255, 1277, [(70,157,928),(160,242,931),(245,333,925),(337,417,924),(425,653,941),(661,745,927),(753,835,933),(839,919,932),(924,1012,929),(1016,1105,927)]),
]


def bare_board(foot, rear, lip, bottom):
    # 用原图木纹补全遮挡的顶面；两层柔影在纸白上渐隐，彼此独立于可见书数。
    # Extend original grain over the hidden top. Two diffuse shadows fade to paper independently of book count.
    board = source.copy()
    grain = source.crop((0, foot + 3, source.width, foot + 8))
    board.paste(grain.resize((source.width, foot - rear + 3), Image.Resampling.BILINEAR), (0, rear - 1))
    contour = Image.new("L", source.size)
    ImageDraw.Draw(contour).polygon([(18,lip),(39,rear),(1137,rear),(1157,lip),(1157,bottom-3),
                                     (1154,bottom),(21,bottom),(18,bottom-3)], fill=255)
    contact = Image.new("L", source.size)
    ambient = Image.new("L", source.size)
    ImageDraw.Draw(contact).ellipse((26,bottom-8,1147,bottom+11), fill=54)
    ImageDraw.Draw(ambient).ellipse((49,bottom-7,1125,bottom+26), fill=28)
    shadows = ImageChops.add(contact.filter(ImageFilter.GaussianBlur(6)),ambient.filter(ImageFilter.GaussianBlur(13)))
    plate = Image.composite(board, ImageChops.invert(shadows), contour.filter(ImageFilter.GaussianBlur(1.25)))
    y = native_y(foot) - HEADROOM
    return plate.resize((W,H),Image.Resampling.LANCZOS).crop((0,y,W,y+PLATE_H))


pixels = pack(native)
heads = bytearray()
for start, foot, back, lip, bottom, books in tiers:
    pixels.extend(pack(bare_board(foot,back,lip,bottom), native_y(foot)-HEADROOM))
    head = bytearray([255]) * W
    for left,right,top in books:
        for x in range(round(left*W/1176),round(right*W/1176)):
            y = native_y(top)
            # 找到纸口的第一个连续实像素；源图的墙面阴影不进入书籍裁片。
            # Find the first solid head pixels, omitting photographed wall shadows from the sprite.
            while y<native_y(top+24) and (native.getpixel((x,y))>224 or native.getpixel((x,y+1))>229):
                y+=1
            head[x]=y-native_y(start)
    heads.extend(head)
(ROOT / "bindings.pn4").write_bytes(pixels+heads)
