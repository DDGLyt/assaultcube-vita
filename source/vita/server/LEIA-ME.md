# Servidor AssaultCube PS Vita (Ubuntu 24.04)

```
sudo apt install make gcc clang zlib1g-dev
sudo ./source/vita/server/instalar.sh
```

O instalador compila o servidor com `VITASERVER=1` e cria o utilizador sem privilegios `acvita` e o servico `acvita`.
Voltar a corre-lo atualiza o programa e os mapas, sem mexer na configuracao, na chave nem nas palavras-passe.

- `/opt/acvita`: programa e mapas (so root escreve)
- `/etc/acvita`: configuracao, `chave.txt` (identidade do servidor) e `senhas.cfg` (administradores)
- `/var/lib/acvita`: dados dos jogadores e registos

## Bots

O instalador compila tambem `ac_bot`, o jogo sem graficos nem som, e liga quatro servicos `acvita-bot@0` a `@3`.
Cada um pergunta ao servidor se ha lugar; so entram quando ha pelo menos um jogador, ate 2 por equipa (em modos sem equipas, ate 4 no total).
Quem entra tira o lugar a um bot. Sem jogadores, saem todos. So o proprio servidor (127.0.0.1) os pode ligar.

- `/opt/acvita/bots`: programa, mapas e caminhos (`bot/waypoints`)
- Dificuldade: ultimo numero de `ExecStart` em `acvita-bot@.service` (0 otimo, 4 fraco)
- Desligar: `sudo systemctl disable --now acvita-bot@{0..3}`

Portas UDP 28763 (jogo) e 28764 (informacoes). A firewall so e alterada com `--firewall`; o router e manual.

- Estado: `systemctl status acvita`
- Registos: `journalctl -u acvita -f`
- Depois de mudar `servidor.txt`: `sudo systemctl restart acvita`

O protocolo proprio (-13001) afasta os clientes normais de PC. Nao e uma protecao: um cliente modificado pode usar o mesmo numero.

Para remover: `sudo systemctl disable --now acvita acvita-bot@{0..3}`, apagar `/etc/systemd/system/acvita.service` e `acvita-bot@.service`, `/opt/acvita`, `/etc/acvita`, `/var/lib/acvita` e `sudo userdel acvita`.
