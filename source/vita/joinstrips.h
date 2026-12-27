template <class V> struct stripjoiner
{
    enum { MAXVERTS = 8192 };

    typedef void (*drawfunc)(const V *v, int n);

    V buf[MAXVERTS];
    int len;

    stripjoiner() : len(0) {}

    void flush(drawfunc draw)
    {
        if(len) draw(buf, len);
        len = 0;
    }

    void addstrip(const V *v, int n, bool quad, drawfunc draw)
    {
        if(n < 3) return;
        if(len + n + 3 > MAXVERTS) flush(draw);
        if(len)
        { // zero-area triangles connect the strips, the new one has to start at an even index to keep its winding
            V last = buf[len - 1];
            if(len & 1) buf[len++] = last;
            buf[len++] = last;
            buf[len++] = v[0];
        }
        for(int i = 0; i < n; i++) buf[len++] = v[quad && i >= 2 ? 5 - i : i];
    }

    void add(const V *v, int n, int size, bool quads, drawfunc draw) // size: vertices per primitive, 0 for one strip
    {
        enum { PIECE = 4096 };
        if(size) for(int i = 0; i + size <= n; i += size) addstrip(v + i, size, quads, draw);
        else for(int i = 0; i + 2 < n; i += PIECE) addstrip(v + i, n - i < PIECE + 2 ? n - i : PIECE + 2, false, draw);
    }
};
