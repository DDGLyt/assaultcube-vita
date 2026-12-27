// ENet sockets for the browser: every datagram is one binary WebSocket message to the bridge

#include <string.h>
#include <emscripten.h>
#define ENET_BUILDING_LIB 1
#include "enet/enet.h"

#define WEB_HOST 0x0100000A

static ENetAddress lastpeer = { WEB_HOST, 0 };
static double timebase = 0;

EM_JS(int, js_open, (), {
    const s = Module.rede = Module.rede || { n: 0, l: {} };
    let url;
    try { url = new URL(Module.ponte || 'ws', location.href); } catch(e) { return -1; }
    url.protocol = url.protocol.replace('http', 'ws');
    const c = { in: [], out: [], ws: null, closed: false };
    try { c.ws = new WebSocket(url); } catch(e) { return -1; }
    c.ws.binaryType = 'arraybuffer';
    c.ws.onopen = () => { for(const d of c.out) c.ws.send(d); c.out = []; };
    c.ws.onmessage = e => { if(e.data instanceof ArrayBuffer && c.in.length < 2048) c.in.push(new Uint8Array(e.data)); };
    c.ws.onclose = c.ws.onerror = () => { c.closed = true; };
    s.l[++s.n] = c;
    return s.n;
});

EM_JS(void, js_close, (int id), {
    const c = Module.rede && Module.rede.l[id];
    if(!c) return;
    delete Module.rede.l[id];
    try { c.ws.close(); } catch(e) {}
});

EM_JS(void, js_send, (int id, const void *data, int len), {
    const c = Module.rede && Module.rede.l[id];
    if(!c || c.closed) return;
    const d = HEAPU8.slice(data, data + len);
    if(c.ws.readyState === 0) { if(c.out.length < 8) c.out.push(d); }
    else if(c.ws.readyState === 1 && c.ws.bufferedAmount < 65536) c.ws.send(d);
});

EM_JS(int, js_receive, (int id, void *data, int max), {
    const c = Module.rede && Module.rede.l[id];
    if(!c || !c.in.length) return 0;
    const d = c.in.shift();
    if(d.length > max) return -2;
    HEAPU8.set(d, data);
    return d.length;
});

EM_JS(int, js_pending, (int id), { const c = Module.rede && Module.rede.l[id]; return c ? c.in.length : 0; });
EM_JS(int, web_netclosed, (), { return Module.rede ? +Object.values(Module.rede.l).some(c => c.closed) : 0; });

int enet_initialize(void) { return 0; }
void enet_deinitialize(void) {}
enet_uint32 enet_time_get(void) { return (enet_uint32) (long long) (emscripten_get_now() - timebase); }
void enet_time_set(enet_uint32 t) { timebase = emscripten_get_now() - t; }

int enet_address_set_host(ENetAddress *address, const char *name) { address->host = WEB_HOST; return 0; }

int enet_address_get_host_ip(const ENetAddress *address, char *name, size_t len)
{
    if(len < 7) return -1;
    strcpy(name, "online");
    return 0;
}

int enet_address_get_host(const ENetAddress *address, char *name, size_t len) { return enet_address_get_host_ip(address, name, len); }

int enet_socket_bind(ENetSocket s, const ENetAddress *address) { return 0; }
int enet_socket_listen(ENetSocket s, int backlog) { return -1; }
ENetSocket enet_socket_create(ENetSocketType type) { return type == ENET_SOCKET_TYPE_DATAGRAM ? js_open() : ENET_SOCKET_NULL; }
int enet_socket_set_option(ENetSocket s, ENetSocketOption option, int value) { return 0; }
int enet_socket_connect(ENetSocket s, const ENetAddress *address) { return -1; }
ENetSocket enet_socket_accept(ENetSocket s, ENetAddress *address) { return ENET_SOCKET_NULL; }
int enet_socket_shutdown(ENetSocket s, ENetSocketShutdown how) { return 0; }
void enet_socket_destroy(ENetSocket s) { if(s != ENET_SOCKET_NULL) js_close(s); }
int enet_socketset_select(ENetSocket max, ENetSocketSet *r, ENetSocketSet *w, enet_uint32 timeout) { return -1; }

int enet_socket_send(ENetSocket s, const ENetAddress *address, const ENetBuffer *buffers, size_t count)
{
    static enet_uint8 packet[ENET_PROTOCOL_MAXIMUM_MTU];
    size_t len = 0;
    for(size_t i = 0; i < count; i++)
    {
        if(len + buffers[i].dataLength > sizeof(packet)) return -1;
        memcpy(packet + len, buffers[i].data, buffers[i].dataLength);
        len += buffers[i].dataLength;
    }
    if(address) lastpeer = *address;
    js_send(s, packet, (int) len);
    return (int) len;
}

int enet_socket_receive(ENetSocket s, ENetAddress *address, ENetBuffer *buffers, size_t count)
{
    int len = js_receive(s, buffers[0].data, (int) buffers[0].dataLength);
    if(len == -2) return 0;
    if(len > 0 && address) *address = lastpeer;
    return len;
}

int enet_socket_wait(ENetSocket s, enet_uint32 *condition, enet_uint32 timeout)
{
    enet_uint32 want = *condition;
    *condition = ENET_SOCKET_WAIT_NONE;
    if(want & ENET_SOCKET_WAIT_SEND) *condition |= ENET_SOCKET_WAIT_SEND;
    if((want & ENET_SOCKET_WAIT_RECEIVE) && js_pending(s)) *condition |= ENET_SOCKET_WAIT_RECEIVE;
    return 0;
}
