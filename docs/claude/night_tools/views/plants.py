# Plants seen side by side: python3 docs/claude/night_tools/views/plants.py OUT.png [--level N] [--pitch D] name:width:middle ...
# (data/objects/NAME.pobj, so many meters across, its middle so high), from
# the project's directory, after build.sh. The atlas by data/textures/pictures.ini
import os, re, subprocess, sys, tempfile
from PIL import Image

arguments = sys.argv[2:]
level, pitch = '0', '6'
while arguments[0].startswith('--'):
    level, pitch = (arguments[1], pitch) if arguments[0] == '--level' else (level, arguments[1])
    arguments = arguments[2:]
atlas = Image.new('RGBA', (8192, 8192))
for line in open('data/textures/pictures.ini'):
    cell = re.match(r'(\d+),(\d+) (\d+)x(\d+) = (\S+)', line)
    if cell and os.path.exists(cell.group(5)):
        x, y, wide, high = map(int, cell.groups()[:4])
        atlas.paste(Image.open(cell.group(5)).convert('RGBA').resize((wide, high)), (x, y))
folder = tempfile.mkdtemp()
open(folder + '/atlas.raw', 'wb').write(atlas.tobytes())
sheet = Image.new('RGB', (700 * len(arguments), 1400))
for i, argument in enumerate(arguments):
    name, wide, middle = argument.split(':')
    for j, yaw in enumerate(('20', '110')):
        subprocess.run(['build/views/plant_view', folder + '/view.ppm', f'data/objects/{name}.pobj', folder + '/atlas.raw', '8192', level, yaw, pitch, wide, middle], check=True)
        sheet.paste(Image.open(folder + '/view.ppm').resize((700, 700)), (700 * i, 700 * j))
sheet.save(sys.argv[1])
