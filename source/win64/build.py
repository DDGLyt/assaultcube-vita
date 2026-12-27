import subprocess,sys,os,concurrent.futures as cf,re

# build.py <source/src> <output> [flags] [prefix with static SDL2, ogg, vorbis and zlib]
src,here=[os.path.abspath(p).replace('\\','/') for p in sys.argv[1:3]]
me=src+'/../win64'
extra=sys.argv[3].split() if len(sys.argv)>3 else []
deps=sys.argv[4].replace('\\','/') if len(sys.argv)>4 else ''
for d in ('oc','os'): os.makedirs(here+'/'+d,exist_ok=True)
mk=open(src+'/Makefile').read().replace('\\\n',' ')
objs=lambda n: re.search(r'^'+n+r'=\s*(.*)$',mk,re.M).group(1).split()
C=[o[:-2] for o in objs('CLIENT_OBJS')]; S=[o.replace('-standalone.o','') for o in objs('SERVER_OBJS')]
fl='-O2 -fomit-frame-pointer -fsigned-char -ffast-math -w -fpermissive'.split()+(['-I'+deps+'/include','-I'+deps+'/include/SDL2'] if deps else [])+'-I. -Ibot -I../enet/include -I../include'.split()+extra
jobs=[(['g++']+fl+['-c',c+'.cpp','-o',here+'/oc/'+c.replace('/','_')+'.o'],src) for c in C]
if not deps: jobs+=[(['g++']+fl+['-DSTANDALONE','-c',c+'.cpp','-o',here+'/os/'+c+'.o'],src) for c in S]
en=['callbacks','compress','host','list','packet','peer','protocol','win32']
jobs+=[(['gcc','-O2','-w','-I../enet/include','-c','../enet/%s.c'%c,'-o',here+'/oc/e_%s.o'%c],src) for c in en]
jobs+=[(['g++','-O2']+(['-I'+deps+'/include/SDL2'] if deps else [])+['-I../include','-c',me+'/img.cpp','-o',here+'/oc/z_img.o'],src),(['g++','-O2','-c',me+'/shim.cpp','-o',here+'/os/z_shim.o'],src)]
if deps: jobs+=[(['g++','-O2']+extra+['-c',me+'/falha.cpp','-o',here+'/oc/z_falha.o'],src)]
if os.environ.get('ONLY'): jobs=[j for j in jobs if os.environ['ONLY'] in j[0][-3]]
def run(j): r=subprocess.run(j[0],cwd=j[1],capture_output=True,text=True); return j[0][-3],r.returncode,r.stderr
bad=0
with cf.ThreadPoolExecutor(10) as ex:
    for n,rc,e in ex.map(run,jobs):
        if e.strip(): print('##',n,rc,'\n'.join([l for l in e.splitlines() if 'error' in l or 'warning' in l][:6]))
        bad+=rc!=0
print('ficheiros',len(jobs),'com erro',bad)
if not bad:
    o=lambda d:[here+'/%s/%s'%(d,f) for f in os.listdir(here+'/'+d) if f.endswith('.o')]
    eo=[x for x in o('oc') if '/e_' in x]; st=['-static-libgcc','-static-libstdc++','-Wl,-Bstatic','-lstdc++','-lpthread','-Wl,-Bdynamic']; D=here+'/dll/'
    libs=[D+'SDL2.dll',D+'OpenAL32.dll',D+'vorbisfile.dll',D+'zlib1.dll']
    if deps:
        subprocess.run(['windres',me+'/assaultcube.rc',here+'/oc/z_res.o'],cwd=me,check=True)
        L=deps+'/lib/'; libs=[L+'libSDL2.a',D+'OpenAL32.dll',L+'libvorbisfile.a',L+'libvorbis.a',L+'libogg.a',L+'libzs.a']+['-l'+l for l in 'imm32 version setupapi oleaut32 gdi32 user32 shell32 advapi32'.split()]
    r=subprocess.run(['g++','-o',here+'/ac_client.exe','-mwindows']+(['-s'] if deps and not os.environ.get('SYM') else [])+o('oc')+libs+['-lopengl32','-lws2_32','-lwinmm','-lole32','-luuid','-lwindowscodecs','-ldbghelp']+st,capture_output=True,text=True); print('cliente',r.returncode,r.stderr[-3000:])
    if deps and not r.returncode: # the static libraries carry the paths of this computer
        d=open(here+'/ac_client.exe','rb').read(); q=os.path.dirname(deps).encode()+b'/'
        for x in {q,q.replace(b'/',b'\\')}: d=d.replace(x,b'/'*len(x))
        open(here+'/ac_client.exe','wb').write(d)
    if not deps: r=subprocess.run(['g++','-o',here+'/ac_server.exe']+o('os')+eo+[D+'zlib1.dll','-lws2_32','-lwinmm','-ldbghelp']+st,capture_output=True,text=True); print('servidor',r.returncode,r.stderr[-2000:])
