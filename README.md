## 1. Visão Geral da Arquitetura: Os Dois Subsistemas ITT no OpenCV

O Intel Instrumentation and Tracing Technology (ITT) API é incorporado ao código-fonte do OpenCV (em `3rdparty/ittnotify`) para permitir coleta de métricas e profiling com ferramentas como o **Intel VTune Profiler**.

Existe uma separação fundamental entre **dois componentes distintos** dentro da pasta `3rdparty/ittnotify`:

| Subsistema | Arquivo C | Variável de Ambiente Lida | Integração com o OpenCV Core |
| :--- | :--- | :--- | :--- |
| **ITT Tracing / Notify Core** | `ittnotify_static.c` | `INTEL_LIBITTNOTIFY64` / `32` | **Embutido diretamente no `opencv_core.dll`** quando compilado com `WITH_ITT=ON` (`modules/core/src/trace.cpp`). |
| **JIT Profiling Agent** | `jitprofiling.c` | `INTEL_JIT_PROFILER64` / `32` | **Não é consumido pelo OpenCV Core**. O OpenCV não exporta `iJIT_NotifyEvent` e não chama este arquivo internamente. |

```
                               ┌─────────────────────────────────────────────────────────────┐
                               │                 OpenCV (3rdparty/ittnotify)                 │
                               └──────────────────────────────┬──────────────────────────────┘
                                                              │
                              ┌───────────────────────────────┴───────────────────────────────┐
                              ▼                                                               ▼
             ┌─────────────────────────────────┐                             ┌─────────────────────────────────┐
             │       ittnotify_static.c        │                             │         jitprofiling.c          │
             │   (ITT Tracing / Notify API)    │                             │      (JIT Profiling Agent)      │
             └────────────────┬────────────────┘                             └────────────────┬────────────────┘
                              │                                                               │
                              ▼                                                               ▼
             ┌─────────────────────────────────┐                             ┌─────────────────────────────────┐
             │  Embutido em opencv_core510.dll │                             │ Apenas em ittnotify.lib estático│
             │  Acionado por CV_TRACE_FUNCTION │                             │ Não exportado pelo opencv_core  │
             └────────────────┬────────────────┘                             └────────────────┬────────────────┘
                              │                                                               │
                              ▼                                                               ▼
             ┌─────────────────────────────────┐                             ┌─────────────────────────────────┐
             │    Lê: INTEL_LIBITTNOTIFY64     │                             │    Lê: INTEL_JIT_PROFILER64     │
             │     Chama: LoadLibraryA()       │                             │    Chama: LoadLibraryExA()      │
             └─────────────────────────────────┘                             └─────────────────────────────────┘
```

## Executaveis de exemplo

O executavel `main` apresenta um menu para escolher entre quatro exemplos:

1. **Intel JIT Profiling**: envia eventos de carga e descarga de metodo pela
   API JIT da Intel. O `poc_dll.dll` e carregado pelo `jitprofiling.c` quando
   `INTEL_JIT_PROFILER64` aponta para ele.
2. **Performance Profile**: executa operacoes OpenCV em uma matriz e informa o
   tempo total e a media por iteracao.
3. **OpenCV Trace / ITT Core**: executa `CV_TRACE_FUNCTION` e
   `CV_TRACE_REGION`. Quando o OpenCV foi compilado com `WITH_ITT=ON`, o
   `opencv_core` consulta `INTEL_LIBITTNOTIFY64` e carrega o `poc_dll.dll`.
4. **PoC DLL via Intel JIT**: aciona explicitamente pelo menu o fluxo JIT que
   carrega a DLL de prova quando `INTEL_JIT_PROFILER64` esta configurada.

Os exemplos estao separados em `examples/jit`, `examples/poc`,
`examples/profile` e `examples/cv_trace`; `src/main.cpp` implementa o menu e
`examples/poc/poc_dll.c` implementa a DLL de prova usada pelos testes. Eles
testam subsistemas diferentes e usam variaveis de ambiente distintas.

Rode `scripts\poc_test.bat` para testar os dois caminhos em processos
independentes: JIT com/sem agente e OpenCV Trace com/sem a DLL ITT. Para o teste
de `INTEL_LIBITTNOTIFY64`, compile o OpenCV com `WITH_ITT=ON`; a prova aparece no
diretorio de execucao do executavel `main`.

### CMake e compilacao multiplataforma

O projeto nao fixa gerador nem compilador. CMake configura os compiladores C e
C++ disponiveis no ambiente e o proprio projeto informa no log o gerador e os
compiladores selecionados. O unico requisito de biblioteca e o OpenCV Core
instalado/compilado (`OpenCV_DIR`) e os fontes ITT JIT
(`ITTNOTIFY_SOURCE_DIR` ou `OPENCV_SOURCE_DIR`).

No VS Code, abra a pasta que contem este `CMakeLists.txt`. A tarefa padrao
**CMake: build main** usa tarefas `process` do proprio VS Code: primeiro
executa `cmake -S/-B`, depois `cmake --build --target main`. Isso evita o
terminal integrado da extensao CMake Tools que falhava ao iniciar. Use
**Ctrl+Shift+B** para compilar. O CMake escolhe o gerador e os compiladores
instalados/selecionados no ambiente; nao ha script de build. `Ctrl+B` por
padrao alterna a barra lateral no VS Code.

Defina os caminhos locais em `cmake.configureSettings` nas configuracoes do
VS Code, ou defina `OpenCV_DIR`, `OPENCV_SOURCE_DIR` e
`ITTNOTIFY_SOURCE_DIR` no ambiente antes de abrir o editor:

```json
"cmake.configureSettings": {
  "OpenCV_DIR": "C:/caminho/para/opencv-build",
  "OPENCV_SOURCE_DIR": "C:/caminho/para/opencv"
}
```

`ITTNOTIFY_SOURCE_DIR` e opcional se `OPENCV_SOURCE_DIR` estiver definido.
Tambem e possivel configurar `CMAKE_PREFIX_PATH` para uma instalacao padrao do
OpenCV.

Exemplo de configuracao comum, deixando o CMake escolher o gerador padrao do
sistema (substitua os caminhos pelos locais instalados no seu computador):

```powershell
cmake -S . -B build\cmake -DOpenCV_DIR="C:\opencv\build" -DOPENCV_SOURCE_DIR="C:\opencv"
cmake --build build\cmake --config Release --target main
```

No Windows com MSVC, o CMake normalmente seleciona o Visual Studio instalado.
Para arquitetura x64, abra o terminal x64 de ferramentas do Visual Studio ou
escolha um kit x64 no CMake Tools. Tambem e possivel escolher Ninja:

```powershell
cmake -S . -B build\ninja -G Ninja -DCMAKE_BUILD_TYPE=Release -DOpenCV_DIR="C:\opencv\build" -DOPENCV_SOURCE_DIR="C:\opencv"
cmake --build build\ninja --target main
```

No MSYS2 ou Cygwin, execute CMake a partir do terminal/kit dessa distribuicao
para que compilador, bibliotecas e ABI venham do mesmo ambiente. Use o gerador
`Ninja` (se instalado) ou o gerador Makefiles correspondente ao seu CMake, por
exemplo `MSYS Makefiles` no MSYS2 ou `Unix Makefiles` no Cygwin:

```bash
cmake -S . -B build/msys2 -G "MSYS Makefiles" -DCMAKE_BUILD_TYPE=Release -DOpenCV_DIR="$MINGW_PREFIX/lib/cmake/opencv4" -DOPENCV_SOURCE_DIR="$HOME/src/opencv"
cmake --build build/msys2 --target main
```

No Linux e macOS, use o CMake do sistema e o gerador padrao, Ninja ou Xcode
conforme instalado. Para geradores de configuracao unica (`Ninja`,
`Unix Makefiles`), defina `CMAKE_BUILD_TYPE=Release` ao configurar. Com Visual
Studio, Xcode ou Ninja Multi-Config, selecione a configuracao no build com
`--config Release`.

Exemplo Linux/macOS com Ninja:

```bash
cmake -S . -B build/ninja -G Ninja -DCMAKE_BUILD_TYPE=Release -DOpenCV_DIR="$HOME/opencv/build" -DOPENCV_SOURCE_DIR="$HOME/opencv"
cmake --build build/ninja --target main
```

Para Ninja com MSVC no Windows, selecione o kit MSVC no CMake Tools ou inicie
o CMake a partir do Developer PowerShell x64, para que o compilador e o linker
do Visual Studio estejam disponiveis.

Se voce possui apenas o codigo-fonte do OpenCV, compile seu modulo `core`
separadamente com CMake (`-DBUILD_LIST=core`); use `-DWITH_ITT=ON` para
reproduzir o teste de carregamento ITT do OpenCV Trace. Em seguida informe o
`OpenCV_DIR` dessa build ao configurar este projeto. Execute `main` no diretorio `bin` do build para acessar o menu.
