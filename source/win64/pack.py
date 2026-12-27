import sys,os,shutil,secrets
A,SP,OUT=[ '\\\\?\\'+os.path.abspath(p) for p in sys.argv[1:4]]; J=lambda *a: os.path.join(*a).replace('/','\\')
os.makedirs(OUT,exist_ok=True)
for d in ('packages','config','bot','mods','docs'): shutil.copytree(J(A,d),J(OUT,d),dirs_exist_ok=True)
for f in ('ac_client.exe','ac_server.exe'): shutil.copy(J(SP,f),OUT)
for f in os.listdir(J(SP,'dll')): shutil.copy(J(SP,'dll',f),OUT)
os.makedirs(J(OUT,'logs'),exist_ok=True)
def w(n,t,crlf=False): open(J(OUT,n),'w',encoding='latin-1',newline='\r\n' if crlf else '\n').write(t)
m=open(J(A,'config','menus.cfg'),encoding='latin-1').read()
o='if $isvita [ menuitem "\\f0Play now" [ playnow ] ]\n'; assert m.count(o)==1
w('config/menus.cfg',m.replace(o,'menuitem "\\f0Play with the PS Vita" [ playtest ]\n')+'\nexec config/menus_pc.cfg\n')
w('config/menus_pc.cfg','''const playtest [
    if (strcmp $curname "unarmed") [ showmenu "Play with the PS Vita" ] [ playtestconnect ]
]

const playtestconnect [
    checkaccount 1
    if (|| (authsetup) (authsetup needpass)) [] [
        authsetup genpre
        authsetup genpriv
        authsetup genpub
        authsetup savepriv
        echo "\\f0created game account"
    ]
    if (authsetup) [ connect 127.0.0.1 28763 ] [ showmenu "enter password" ]
]

newmenu "Play with the PS Vita"
menuitemtextinput "Nickname: " "result $curname" [ name $arg1 ]
menuitem "" -1
menuitem "\\f2[ Play ]" [ playtestconnect ]
''')
if not os.path.exists(J(OUT,'config/servidor_chave.txt')): w('config/servidor_chave.txt','-Y '+secrets.token_hex(32)+'\n')
w('logs/LEIA-ME.txt','Registos do servidor.\n',True)
w('config/servidor_teste.txt','''-Cconfig/servidor_chave.txt
-n Teste PS Vita + PC
-o \\f0Servidor de teste PS Vita + PC
-f 28763
-c 8
-kA0
-rconfig/maprot_teste.cfg
-LF1
''')
M='ctf|dm|htf|ktf|lss|osok|pf|surv|tdm|tktf|tlss|tosok|tpf|tsurv'
w('config/maprot_teste.cfg','* %s mintime:4 maxtime:20 time:10 manual:1\n'%M+''.join('%s dm|osok|tdm manual:0 weight:50 minplayers:0 maxplayers:8\n'%x for x in ('ac_complex','ac_douze')))
w('1-Servidor.bat','''@echo off
cd /d "%~dp0"
title Servidor AssaultCube - deixa esta janela aberta
echo Enderecos deste PC (usa o da tua rede local se a Vita nao encontrar o servidor):
ipconfig | findstr /c:"IPv4"
echo.
ac_server.exe -Cconfig/servidor_teste.txt
pause
''',True)
w('2-Jogar.bat','''@echo off
cd /d "%~dp0"
start "" ac_client.exe --home=perfil --init
''',True)
w('LEIA-ME.txt',"""AssaultCube para PC, para testar com a PS Vita

1. Abre "1-Servidor.bat" e deixa a janela aberta.
   Se a firewall do Windows perguntar, autoriza o ac_server.exe em redes privadas e publicas
   (a rede deste PC esta marcada como publica).
2. Abre "2-Jogar.bat" e escolhe "Play with the PS Vita", o primeiro item do menu.
3. Na Vita, ligada ao mesmo router: "Play now", com o endereco do servidor vazio.
   Se nao encontrar o servidor, escreve o IPv4 mostrado na janela do servidor (192.168.x.x), porta 28763.

Partidas de 10 minutos, com ate 8 jogadores. O servidor so funciona na tua rede.
Registos: logs\\serverlog_*.txt (servidor), perfil\\clientlog.txt (PC) e ux0:data/assaultcube/vita.log (Vita).
Nao partilhes o ficheiro config\\servidor_chave.txt.
Esta pasta e so para testes teus: usa DLL copiadas de programas instalados neste PC.
""",True)
