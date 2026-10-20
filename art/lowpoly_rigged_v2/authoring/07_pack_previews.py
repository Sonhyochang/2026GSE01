from pathlib import Path
from PIL import Image, ImageDraw
out=Path(__file__).resolve().parents[1]
for clip in ['Walk_IP','Run_IP','Jump','Turn_L90']:
 paths=sorted((out/'motion_frames'/clip).glob('*.png'))
 frames=[Image.open(p).convert('RGB') for p in paths]
 looped=clip.endswith('_IP')
 if looped:frames=frames[:-1]
 durations=[33 if i%3!=2 else 34 for i in range(len(frames))]
 if not looped:durations[-1]=700
 frames[0].save(out/('motion_'+clip+'.webp'),save_all=True,append_images=frames[1:],duration=durations,loop=0 if looped else 1,quality=83,method=4)
 # Contact sheets complement the animated preview with inspectable poses.
 indices=[round(i*(len(paths)-1)/5) for i in range(6)]
 sheet=Image.new('RGB',(1800,850),(22,28,30));draw=ImageDraw.Draw(sheet)
 for j,i in enumerate(indices):
  im=Image.open(paths[i]).convert('RGB');im.thumbnail((600,400))
  x=(j%3)*600;y=(j//3)*425
  sheet.paste(im,(x,y));draw.text((x+12,y+402),f'{clip} / frame {i+1}',fill=(235,235,225))
 sheet.save(out/('poses_'+clip+'.jpg'),quality=90)
 print('Packed',clip,len(frames),'frames')
