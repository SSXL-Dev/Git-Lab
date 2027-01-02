# Merges the translation sources into arabic.txt (built into libArabic.so)
import zlib, os, re
os.chdir(os.path.dirname(os.path.abspath(__file__)))
def jamcrc(k): return (~zlib.crc32(k.upper().encode())) & 0xffffffff
def clean(t):
    t = re.sub('\u00a0{6}', '\u00a0' * 9, t.replace('{}', '\u00a0' * 6))  # room for a button icon
    return re.sub(r'~(?!n~|widget)[a-zA-Z<>]~', '', t).strip(' ')
lines = {}
for name in ('ar.txt', 'icons_keys.txt', 'menu_ar.txt', 'story1.txt', 'story2.txt', 'story3.txt', 'extra.txt'):
    for l in open(name, encoding='utf-8').read().splitlines():
        if '|' not in l or l.startswith(';'): continue
        k, t = l.split('|', 1)
        if name in ('ar.txt', 'icons_keys.txt'): k = '#' + k
        if name == 'story3.txt': k = '#%x' % int(k)
        lines[int(k[1:], 16) if k[0] == '#' else jamcrc(k)] = (k, clean(t))
with open('arabic.txt', 'w', encoding='utf-8', newline='\n') as f:
    f.write('; auto v0.15  (delete this first line to keep your own edits after an update)\n')
    f.write('; One line per string:  KEY|text  or  #hash|text     ~n~ = new line\n')
    f.writelines(f'{k}|{t}\n' for k, t in lines.values())
print(len(lines), 'lines')
