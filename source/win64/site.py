import hashlib
import os
import shutil
import sys

zipfile, out = sys.argv[1:3]
here = os.path.join(os.path.dirname(os.path.abspath(__file__)), 'site')
with open(zipfile, 'rb') as f:
    data = f.read()
sha = hashlib.sha256(data).hexdigest()
name = os.path.basename(zipfile)
os.makedirs(out, exist_ok=True)
for n in os.listdir(here):
    if n != 'index.html':
        shutil.copy(os.path.join(here, n), out)
shutil.copy(zipfile, out)
shutil.copy(os.path.join(os.path.dirname(zipfile), 'licencas-pc.txt'), os.path.join(out, 'licencas.txt'))
with open(os.path.join(here, 'index.html'), encoding='utf-8') as f:
    t = f.read()
for k, v in {'FICHEIRO': name, 'VERSAO': sha[:10], 'NUMERO': name.split('-v')[1][:-4], 'TAMANHO': '%.0f' % (len(data) / 1048576), 'SHA': sha}.items():
    t = t.replace('@%s@' % k, v)
with open(os.path.join(out, 'index.html'), 'w', encoding='utf-8', newline='\n') as f:
    f.write(t)
print(name, len(data), sha)
