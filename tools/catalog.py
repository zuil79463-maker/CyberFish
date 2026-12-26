from pathlib import Path
from PIL import Image, ImageFont, ImageDraw

def generate():
    names=('蓝吊鱼','小丑鱼','黄吊鱼','水母','绿吊鱼','斑马异型','斗鱼','飞角鱼','海龟','海马','金鱼','狮子鱼','蝶鱼')
    font=ImageFont.truetype('C:/Windows/Fonts/msyh.ttc',17)
    blob=bytearray()
    for name in names:
        label=Image.new('L',(208,28))
        draw=ImageDraw.Draw(label)
        draw.text((104,13),name,fill=255,font=font,anchor='mm')
        blob.extend(bytes([1,0]))
        blob.extend(label.tobytes())
    dest=Path(__file__).resolve().parents[1]/'main/fish/catalog.dat'
    dest.write_bytes(blob)
    print(len(blob),'bytes')
if __name__=='__main__':
    generate()

