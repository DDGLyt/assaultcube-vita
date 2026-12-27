#!/bin/bash
set -euo pipefail
umask 022
usage() { echo "Uso: sudo ./instalar.sh [--porta N] [--firewall]"; echo "  --porta N    porta UDP do jogo (N+1 serve para as informacoes); por defeito 28763"; echo "  --firewall   abre as duas portas UDP no ufw"; }
PORTA=; FW=0
while [ $# -gt 0 ]; do
    case "$1" in
        --porta) PORTA="${2:-}"; [[ "$PORTA" =~ ^[0-9]+$ ]] && [ "$PORTA" -ge 1024 ] && [ "$PORTA" -le 65534 ] || { echo "Porta invalida"; exit 1; }; shift 2 ;;
        --firewall) FW=1; shift ;;
        -h|--help) usage; exit 0 ;;
        *) usage; exit 1 ;;
    esac
done
[ "$(id -u)" = 0 ] || { echo "Corre com sudo."; exit 1; }
AQUI="$(cd "$(dirname "$0")" && pwd)"
RAIZ="$(cd "$AQUI/../../.." && pwd)"
[ -f "$RAIZ/source/src/server.cpp" ] && [ -d "$RAIZ/packages/maps/official" ] || { echo "Faltam ficheiros do jogo em $RAIZ"; exit 1; }
FALTA=()
command -v make >/dev/null || FALTA+=(make)
command -v gcc >/dev/null || FALTA+=(gcc)
command -v clang++ >/dev/null || FALTA+=(clang)
[ -f /usr/include/zlib.h ] || FALTA+=(zlib1g-dev)
[ ${#FALTA[@]} = 0 ] || { echo "Falta instalar: sudo apt install ${FALTA[*]}"; exit 1; }

OPT=/opt/acvita; ETC=/etc/acvita; VAR=/var/lib/acvita
id acvita >/dev/null 2>&1 || useradd --system --user-group --home-dir "$VAR" --no-create-home --shell /usr/sbin/nologin acvita

echo "A compilar..."
OBRA="$(mktemp -d /tmp/acvita.XXXXXX)"
trap 'rm -rf "$OBRA"' EXIT
cp -r "$RAIZ/source" "$OBRA/source"
chmod +x "$OBRA/source/enet/configure" "$OBRA/source/enet/install-sh" "$OBRA/source/enet/missing" "$OBRA/source/enet/depcomp"
chown -R acvita:acvita "$OBRA"
if ! runuser -u acvita -- make -C "$OBRA/source/src" server bots VITASERVER=1 -j"$(nproc)" >"$OBRA/make.log" 2>&1; then
    tail -40 "$OBRA/make.log"; exit 1
fi

systemctl stop acvita-bot@{0..3} acvita 2>/dev/null || true
install -d -m 755 "$OPT" "$OPT/packages/maps/official"
install -m 755 "$OBRA/source/src/ac_server" "$OPT/ac_server"
find "$OPT/packages/maps/official" -maxdepth 1 -type f -name '*.cgz' -delete
while read -r m; do install -m 644 "$RAIZ/packages/maps/official/$m.cgz" "$OPT/packages/maps/official/"; done <"$AQUI/../mapas.txt"
B="$OPT/bots"
install -d -m 755 "$B" "$B/config" "$B/bot/waypoints" "$B/packages/maps/official"
install -m 755 "$OBRA/source/src/ac_bot" "$B/ac_bot"
install -m 644 "$RAIZ"/config/{scripts,default_map_settings}.cfg "$B/config/"
find "$RAIZ/bot" -maxdepth 1 -type f -exec install -m 644 -t "$B/bot" {} +
while read -r m; do
    install -m 644 "$RAIZ/packages/maps/official/$m.cgz" "$B/packages/maps/official/"
    install -m 644 "$RAIZ/bot/waypoints/$m.wpt" "$B/bot/waypoints/"
done <"$AQUI/../mapas.txt"
chown -R root:root "$OPT"

install -d -m 750 -o root -g acvita "$ETC"
for f in "$RAIZ"/config/{forbidden.cfg,geoip.cfg,motd_en.txt,nicknameblacklist.cfg,serverblacklist.cfg,serverinfo_en.txt} "$AQUI"/config/*; do
    d="$ETC/$(basename "$f")"
    if [ -f "$f" ] && [ ! -e "$d" ]; then install -m 640 -o root -g acvita "$f" "$d"; fi
done
segredo() { head -c "$1" /dev/urandom | od -An -vtx1 | tr -d ' \n'; }
novo() { (umask 077; cat >"$1.novo"); chown root:acvita "$1.novo"; chmod 640 "$1.novo"; mv "$1.novo" "$1"; }
[ -e "$ETC/chave.txt" ] || echo "-Y $(segredo 32)" | novo "$ETC/chave.txt"
[ -e "$ETC/senhas.cfg" ] || segredo 12 | novo "$ETC/senhas.cfg"
[ -z "$PORTA" ] || sed -i "s/^-f .*/-f $PORTA/" "$ETC/servidor.txt"
PORTA="$(sed -n 's/^-f *\([0-9]*\).*/\1/p' "$ETC/servidor.txt")"; PORTA="${PORTA:-28763}"

install -d -m 750 -o acvita -g acvita "$VAR" "$VAR/logs" "$VAR/logs/debug" "$VAR/vitas" "$VAR/demos"
ln -sfn "$ETC" "$VAR/config"
ln -sfn "$OPT/packages" "$VAR/packages"

install -m 644 "$AQUI/acvita.service" /etc/systemd/system/acvita.service
sed "s/ 28763 / $PORTA /" "$AQUI/acvita-bot@.service" >/etc/systemd/system/acvita-bot@.service
systemctl daemon-reload
systemctl enable acvita acvita-bot@{0..3}
systemctl restart acvita
systemctl restart acvita-bot@{0..3}
if [ "$FW" = 1 ]; then ufw allow "$PORTA:$((PORTA+1))/udp" comment "AssaultCube PS Vita"; fi
sleep 3
systemctl --no-pager --lines=15 status acvita || true
systemctl is-active --quiet acvita || { echo "O servidor nao arrancou."; exit 1; }
echo
echo "Servidor ligado na porta UDP $PORTA (informacoes: $((PORTA+1)))."
[ "$FW" = 1 ] || echo "A firewall nao foi alterada: volta a correr com --firewall para a abrir no ufw."
echo "Palavra-passe de administrador: sudo cat $ETC/senhas.cfg"
