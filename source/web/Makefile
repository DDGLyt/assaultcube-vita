# browser version, built with Emscripten: make -C source/web -j

ROOT= ../..
SRC= ../src
OUT?= build
VERSION?= 0.56

CC= emcc
CXX= em++
FLAGS= -O2 -fno-strict-aliasing -Wno-deprecated-declarations -I$(SRC) -I$(SRC)/bot -I../enet/include
PORTS= -sUSE_SDL=2 -sUSE_SDL_IMAGE=2 -sSDL2_IMAGE_FORMATS=jpg,png -sUSE_ZLIB=1 -sUSE_VORBIS=1 -sUSE_OGG=1
CXXFLAGS= $(FLAGS) $(PORTS) -DVITACLIENT '-DVITA_VERSION="$(VERSION)"' -Wno-writable-strings
CFLAGS= $(FLAGS) -DHAS_SOCKLEN_T -DHAS_POLL -DHAS_FCNTL -DHAS_INET_PTON -DHAS_INET_NTOP -DHAS_MSGHDR_FLAGS
LDFLAGS= -O2 $(PORTS) -lopenal -sLEGACY_GL_EMULATION=0 -sALLOW_MEMORY_GROWTH=1 -sINITIAL_MEMORY=134217728 -sSTACK_SIZE=4194304 \
	-sASYNCIFY=1 -sASYNCIFY_ONLY=['main','__main_argc_argv','__original_main','playintro()','web_sleep(int)'] \
	-sEXPORTED_FUNCTIONS=_main,_web_bye,_web_tick -sEXPORTED_RUNTIME_METHODS=FS,IDBFS -lidbfs.js -sFORCE_FILESYSTEM=1 -sENVIRONMENT=web -sEXIT_RUNTIME=0 $(EXTRA)

GAME= aimassist intro crypto audiomanager autodownload client clientgame clients2c command console docs editing entities http log main menus \
	oggstream openal packetqueue physics protocol rendercubes rendergl renderhud rendermodel renderparticles rendertext rndmap scoreboard \
	serverms server serverbrowser shadow soundlocation soundscheduler stream texture tools water weapon wizard world worldio worldlight \
	worldocull worldrender zip bot/bot bot/botmanager bot/bot_ai bot/bot_util bot/bot_waypoint bot/ac_bot bot/ac_bot_ai
ENET= callbacks compress host list packet peer protocol
OBJS= $(GAME:%=$(OUT)/o/%.o) $(OUT)/o/webgl.o $(OUT)/o/web.o $(ENET:%=$(OUT)/o/enet/%.o) $(OUT)/o/enet_web.o

all: $(OUT)/site/ac.js $(OUT)/site/ac.bin $(OUT)/site/index.html

$(OUT)/site/ac.js: $(OBJS)
	@mkdir -p $(@D)
	$(CXX) $(LDFLAGS) -o $@ $(OBJS)

$(OUT)/o/enet/%.o: ../enet/%.c
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) -c -o $@ $<

$(OUT)/o/enet_web.o: enet_web.c
	@mkdir -p $(@D)
	$(CC) $(CFLAGS) -c -o $@ $<

$(OUT)/o/web.o $(OUT)/o/webgl.o: $(OUT)/o/%.o: %.cpp web.h webgl.h
	@mkdir -p $(@D)
	$(CXX) $(CXXFLAGS) -c -o $@ $<

$(OUT)/o/%.o: $(SRC)/%.cpp
	@mkdir -p $(@D)
	$(CXX) $(CXXFLAGS) -MMD -c -o $@ $<

$(OUT)/site/ac.bin: $(shell find $(ROOT)/config $(ROOT)/packages $(ROOT)/bot -type f) pack.sh pack.py ../vita/pack.py ficheiros.txt web.cfg startscreen_web.jpg
	sh pack.sh $(ROOT) $(OUT)

$(OUT)/site/index.html: index.html icone.svg $(OUT)/site/ac.js $(OUT)/site/ac.bin
	cp icone.svg $(@D)
	sed "s/@VERSAO@/$$(cat $(@D)/ac.js $(@D)/ac.wasm $(@D)/ac.bin | sha1sum | cut -c1-10)/g; s/@TAMANHO@/$$(wc -c < $(@D)/ac.bin)/" $< > $@
	cd $(@D) && gzip -9 -k -f -n ac.js ac.wasm ac.bin dados.js licencas.txt

-include $(shell find $(OUT)/o -name '*.d' 2>/dev/null)
