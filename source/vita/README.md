# AssaultCube na PS Vita

Precisa do VitaSDK com estes pacotes do vdpm: vitaGL, vitaShaRK, SceShaccCgExt, libmathneon, sdl2_vitagl, sdl2_image, libwebp, openal-soft, libogg, libvorbis.

```sh
export VITASDK=C:/vitasdk
cmake -G Ninja -S source/vita -B build-vita
cmake --build build-vita
```

No Windows, usa uma pasta com caminho curto. O resultado é `build-vita/assaultcube.vpk`.

Os dados são lidos de `app0:` e tudo o que o jogo escreve fica em `ux0:data/assaultcube/`. O registo da Vita é `vita.log`; o do arranque anterior é `vita_anterior.log`.
A consola precisa de `ur0:data/libshacccg.suprx`.
