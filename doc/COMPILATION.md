# Compilacao e execucao

## Requisitos

- CMake 3.16 ou superior.
- Um compilador C/C++ suportado pelo CMake (MSVC, GCC ou Clang).
- OpenCV Core compilado/instalado, com `OpenCVConfig.cmake`.
- Fontes `3rdparty/ittnotify/src/ittnotify` do OpenCV para o exemplo JIT.
- Para testar carregamento via OpenCV Trace, OpenCV Core compilado com `WITH_ITT=ON`.

O CMake nao define `CMAKE_GENERATOR` nem impõe um compilador. Ao configurar,
mostra o gerador e os compiladores encontrados. Passe `OpenCV_DIR` e
`OPENCV_SOURCE_DIR`/`ITTNOTIFY_SOURCE_DIR` como cache variables ou variaveis de
ambiente. Se o OpenCV estiver em um prefixo conhecido pelo CMake, normalmente
basta definir `CMAKE_PREFIX_PATH`.

## Build portavel

Substitua os exemplos abaixo pelos caminhos do OpenCV instalado no ambiente.

```powershell
cmake -S . -B build\cmake -DOpenCV_DIR="C:\opencv\build" -DOPENCV_SOURCE_DIR="C:\opencv"
cmake --build build\cmake --config Release --target sample
```

Para geradores de configuracao unica, como Ninja e Makefiles, informe o tipo
durante a configuracao:

```powershell
cmake -S . -B build\ninja -G Ninja -DCMAKE_BUILD_TYPE=Release -DOpenCV_DIR="C:\opencv\build" -DOPENCV_SOURCE_DIR="C:\opencv"
cmake --build build\ninja --target sample
```

## Windows: MSVC, Ninja, MSYS2 e Cygwin

No Windows, o CMake normalmente detecta a instalacao do Visual Studio. Use um
terminal x64 do Visual Studio ou selecione o kit MSVC x64 no CMake Tools.
Visual Studio e Ninja Multi-Config aceitam `--config Release`; Ninja simples
precisa de `-DCMAKE_BUILD_TYPE=Release`.

MSYS2 e Cygwin usam suas proprias toolchains e bibliotecas. Execute o CMake a
partir do terminal/kit do ambiente desejado e nao misture bibliotecas MSVC com
GCC/MinGW ou Cygwin. Escolha `Ninja`, `MSYS Makefiles` (MSYS2) ou
`Unix Makefiles` (Cygwin), conforme instalado:

```bash
cmake -S . -B build/msys2 -G "MSYS Makefiles" -DCMAKE_BUILD_TYPE=Release -DOpenCV_DIR="$MINGW_PREFIX/lib/cmake/opencv4" -DOPENCV_SOURCE_DIR="$HOME/src/opencv"
cmake --build build/msys2 --target sample
```

## Linux e macOS

O gerador padrao do CMake, Ninja, Unix Makefiles ou Xcode pode ser utilizado.
Para Ninja/Makefiles, defina `CMAKE_BUILD_TYPE=Release`. Use OpenCV e os fontes
ITT compilados para a mesma plataforma/toolchain.

```bash
cmake -S . -B build/ninja -G Ninja -DCMAKE_BUILD_TYPE=Release -DOpenCV_DIR="$HOME/opencv/build" -DOPENCV_SOURCE_DIR="$HOME/opencv"
cmake --build build/ninja --target sample
```

## Compilar OpenCV Core a partir do codigo-fonte

O OpenCV e configurado como build separado; este projeto apenas consome seu
pacote CMake. Para ativar o ITT no Trace, configure o OpenCV com `WITH_ITT=ON`:

```powershell
cmake -S C:\opencv -B C:\opencv-build -DBUILD_LIST=core -DBUILD_TESTS=OFF -DBUILD_PERF_TESTS=OFF -DBUILD_EXAMPLES=OFF -DWITH_ITT=ON
cmake --build C:\opencv-build --config Release --target opencv_core

cmake -S . -B build\cmake -DOpenCV_DIR=C:\opencv-build -DOPENCV_SOURCE_DIR=C:\opencv
cmake --build build\cmake --config Release --target sample
```

Com `WITH_ITT=OFF`, o trace do OpenCV continua podendo executar sem carregar o
agente configurado em `INTEL_LIBITTNOTIFY32/64`; esse e o controle negativo do
teste.

## VS Code

Abra a pasta do projeto no VS Code. A tarefa padrao **CMake: build sample**
primeiro configura com `cmake -S/-B` e depois executa `cmake --build
--target sample` em tarefas `process` nativas do VS Code. Ela nao depende do
terminal integrado do CMake Tools nem de scripts `.bat`. **Ctrl+Shift+B**
executa essa tarefa; `Ctrl+B` e o atalho padrao de alternancia da barra lateral.
O CMake seleciona o gerador e compiladores disponiveis no ambiente. Para
selecionar outro kit, configure-o no CMake Tools ou defina `CMAKE_GENERATOR` no
ambiente antes de chamar a tarefa.

Se o OpenCV nao for localizado automaticamente, informe
`OpenCV_DIR`/`OPENCV_SOURCE_DIR` nas variaveis de ambiente, ou configure e
instale o OpenCV em um prefixo conhecido por `CMAKE_PREFIX_PATH`.

Exemplo de configuracao por workspace:

```json
"cmake.configureSettings": {
  "OpenCV_DIR": "C:/caminho/para/opencv-build",
  "OPENCV_SOURCE_DIR": "C:/caminho/para/opencv"
}
```

Execute o binario `sample` gerado na pasta `bin` do build. No Windows, configure
`INTEL_JIT_PROFILER32/64` ou `INTEL_LIBITTNOTIFY32/64` para o caminho da DLL de
prova ao rodar os cenarios documentados em `scripts/poc_test.bat`.
