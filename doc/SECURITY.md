# Análise Técnica de Segurança: CWE-427 no JIT Profiling Intel ITT (OpenCV).

Este documento aprofunda o mecanismo de funcionamento, a análise técnica das flags do Windows e o vetor de vulnerabilidade **CWE-427 (*Uncontrolled Search Path Element*)** identificado no módulo `3rdparty/ittnotify/src/ittnotify/jitprofiling.c` integrado ao OpenCV.

---

## 1. Visão Geral da Arquitetura: Intel ITT e JIT Profiling.

O Intel Instrumentation and Tracing Technology (ITT) API é uma biblioteca da Intel incorporada ao OpenCV para coletar métricas de desempenho e profiling através de ferramentas como **Intel VTune Profiler**.

Dentro da pasta `3rdparty/ittnotify`, existem dois subsistemas distintos:
1. **ITTNotify Core (`ittnotify_static.c`)**: Responsável por marcadores de timeline, contadores, tarefas e agrupamentos de profiling geral (usa as variáveis de ambiente `INTEL_LIBITTNOTIFY32` / `INTEL_LIBITTNOTIFY64`).
2. **JIT Profiling Agent (`jitprofiling.c`)**: Responsável por notificar o profiler sobre código gerado ou compilado dinamicamente (*Just-In-Time*). Ele foi projetado para carregar um coletor externo em tempo de execução via biblioteca dinâmica (DLL no Windows, `.so` no Linux/Android).

Historicamente, o código da Intel carregava uma biblioteca fixa chamada **`BistroJavaCollector.dll`** (mencionada explicitamente no comentário da linha 54 de `jitprofiling.c`):
```c
/* loadiJIT_Funcs() : this function is called just in the beginning
 * and is responsible to load the functions from BistroJavaCollector.dll
 */
```
Com a evolução do VTune, a Intel adicionou a capacidade de trocar dinamicamente o coletor sem recompilar o binário, introduzindo a macro `NEW_DLL_ENVIRONMENT_VAR` para ler o caminho de uma DLL externa a partir de uma variável de ambiente.

---

## 2. Como é Feita a Troca da DLL (Fluxo Passo a Passo).

### 2.1. Seleção da Variável em Tempo de Compilação
No arquivo `3rdparty/ittnotify/src/ittnotify/jitprofiling.c` (linhas 23–29):
```c
#ifndef NEW_DLL_ENVIRONMENT_VAR
#if ITT_ARCH==ITT_ARCH_IA32
#define NEW_DLL_ENVIRONMENT_VAR         "INTEL_JIT_PROFILER32"
#else
#define NEW_DLL_ENVIRONMENT_VAR         "INTEL_JIT_PROFILER64"
#endif
#endif
```
* Em builds de **32 bits** (`x86`), a variável lida é `INTEL_JIT_PROFILER32`.
* Em builds de **64 bits** (`x64`), a variável lida é `INTEL_JIT_PROFILER64`.

### 2.2. O Mecanismo de Inicialização (`loadiJIT_Funcs`).
O carregamento segue a seguinte máquina de estados:

```mermaid
sequenceDiagram
    autonumber
    participant App as sample.exe
    participant ITT as jitprofiling.c (loadiJIT_Funcs)
    participant Win as Windows Kernel / Win32 API
    participant Ext as DLL Externa (poc_dll.dll)

    App->>ITT: iJIT_NotifyEvent() ou iJIT_IsProfilingActive()
    ITT->>ITT: Verifica se já carregou (bDllWasLoaded)
    Note over ITT: Se não carregado, consulta variável de ambiente
    ITT->>Win: GetEnvironmentVariableA("INTEL_JIT_PROFILER64", NULL, 0)
    
    alt Variável NÃO Definida (Baseline)
        Win-->>ITT: Retorna 0 (variável ausente)
        ITT->>ITT: iJIT_DLL_is_missing = 1
        ITT-->>App: Retorna 0 (Profiling inativo, baseline seguro)
    else Variável Definida com Caminho
        Win-->>ITT: Retorna tamanho da string
        ITT->>Win: GetEnvironmentVariableA("INTEL_JIT_PROFILER64", dllName, len)
        ITT->>ITT: isValidAbsolutePath(dllName)
        Note over ITT: Validação frágil: apenas checa se inicia com X:\ ou \\
        ITT->>Win: LoadLibraryExA(dllName, NULL, LOAD_WITH_ALTERED_SEARCH_PATH)
        Win->>Ext: Mapeia DLL e executa DllMain(DLL_PROCESS_ATTACH)
        Ext-->>Win: Código da DLL executado
        Win-->>ITT: Retorna HINSTANCE (m_libHandle)
        ITT->>Win: GetProcAddress(m_libHandle, "Initialize")
        ITT->>Win: GetProcAddress(m_libHandle, "NotifyEvent")
        ITT->>Ext: Chama Initialize()
        Ext-->>ITT: Retorna 1 (iJIT_SAMPLING_ON)
        ITT->>ITT: bDllWasLoaded = 1, iJIT_DLL_is_missing = 0
        ITT-->>App: Retorna 1 (Sucesso)
    end
```

---

## 3. A Flag do Windows: `LOAD_WITH_ALTERED_SEARCH_PATH`

A chamada crítica em `jitprofiling.c` (linha 195) é:
```c
m_libHandle = LoadLibraryExA(dllName, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
```

Para entender por que essa flag é perigosa quando combinada com entrada não confiável, é preciso comparar a **ordem de busca padrão do Windows** com a **ordem alterada**.

### 3.1. Ordem de Busca Padrão do Windows (*Standard DLL Search Order*)
Quando uma aplicação chama `LoadLibraryA("minha.dll")` ou `LoadLibraryExA` sem flags de alteração de caminho, o Windows procura a DLL e quaisquer dependências na seguinte ordem:

1. **Diretório do Executável**: A pasta onde reside o `.exe` que iniciou o processo.
2. **Diretório do Sistema (`System32`)**: `C:\Windows\System32`.
3. **Diretório do Sistema de 16 bits**: `C:\Windows\System` (legado).
4. **Diretório do Windows**: `C:\Windows`.
5. **Diretório de Trabalho Atual (Current Working Directory - CWD)**: A pasta de onde o comando foi invocado.
6. **Diretórios na variável de ambiente `%PATH%`**.

### 3.2. O que a flag `LOAD_WITH_ALTERED_SEARCH_PATH` (0x00000008) faz?
De acordo com a [documentação técnica oficial da Microsoft para LoadLibraryEx](https://learn.microsoft.com/windows/win32/api/libloaderapi/nf-libloaderapi-loadlibraryexa):

> *"If this value is used and `lpLibFileName` specifies an absolute path, the system uses the alternate search strategy... The directory that contains the specified module is searched instead of the directory of the executable."*

Quando `LOAD_WITH_ALTERED_SEARCH_PATH` está ativo:
1. O diretório onde a DLL alvo está gravada **substitui** o diretório do executável como o **primeiro local** pesquisado para resolver todas as dependências daquela DLL.
2. Se a DLL carregar recursivamente outras dependências (por exemplo, chamando `LoadLibrary` implícito via Import Table), o Windows buscará primeiro nessa pasta controlada pelo usuário.

### 3.3. Por que isso agrava a vulnerabilidade?
1. **Quebra de Isolamento do Processo**: Se um invasor puder controlar a pasta onde a DLL está gravada (por exemplo, `C:\Users\Public\poc.dll` ou um compartilhamento de rede SMB `\\atacante\share\poc.dll`), ele pode também colocar arquivos com nomes idênticos a DLLs de sistema (`version.dll`, `uxtheme.dll`, etc.) na mesma pasta.
2. **DLL Planting / DLL Side-Loading**: O Windows carregará as dependências da pasta do invasor antes de consultar as pastas oficiais do sistema operacional.
3. **Advertência Explícita da Microsoft**:
   > *"Do not use `LOAD_WITH_ALTERED_SEARCH_PATH` with relative paths or untrusted directories. Doing so can cause the application to load an unintended DLL, resulting in security vulnerabilities."*

---

## 4. Análise da Validação: Por que `isValidAbsolutePath()` Falha?

No arquivo `jitprofiling.c` (linhas 118–146):
```c
static int isValidAbsolutePath(char *path, size_t maxPathLength)
{
    ...
    if (pathLength > 2)
    {
        if (isalpha(path[0]) && path[1] == ':' && path[2] == '\\')
        {
            return 1;
        }
        else if (path[0] == '\\' && path[1] == '\\')
        {
            return 1;
        }
    }
    return 0;
}
```

### Problemas Críticos dessa Verificação:
1. **Não restringe diretórios com permissão de escrita de usuários comuns**:
   Qualquer caminho como `C:\Users\marco\poc.dll`, `C:\Temp\poc.dll`, `C:\Users\Public\poc.dll` retorna `1` (`true`).
2. **Permite caminhos UNC de rede (`\\servidor\compartilhamento`)**:
   A condição `path[0] == '\\' && path[1] == '\\'` valida explicitamente caminhos UNC! Isso permite que o OpenCV tente carregar uma DLL diretamente de um servidor remoto SMB da internet ou da rede local.
3. **Não valida assinatura digital (Authenticode)**:
   Não há conferência se a DLL pertence à Intel, à Microsoft ou se é um executável malicioso recém-compilado.
4. **Não valida propriedade do arquivo (DACL / SACL)**:
   Não verifica se o arquivo pertence ao Administrador ou ao `NT AUTHORITY\SYSTEM`.

---

## 5. Resultados Práticos dos Testes Executados no Sample

Os testes de baseline e carregamento da DLL auxiliar podem ser reproduzidos com
o script [poc_test.bat](../scripts/poc_test.bat). Ele executa processos
separados para isolar o estado de inicializacao dos dois subsistemas ITT:
JIT Profiling (`INTEL_JIT_PROFILER64`) e OpenCV Trace/ITT Core
(`INTEL_LIBITTNOTIFY64`).

| Teste | Configuracao | Variavel | Prova esperada |
| :--- | :--- | :--- | :--- |
| **1. Baseline JIT** | Qualquer | `INTEL_JIT_PROFILER64` vazia | Nenhum carregamento da DLL auxiliar. |
| **2. JIT Profiling** | JIT ITT ligado ao sample | `INTEL_JIT_PROFILER64=...\poc_dll.dll` | `jitprofiling.c` carrega a DLL; `DllMain` e `Initialize()` registram a prova. |
| **3. Baseline OpenCV Trace** | OpenCV Core com `WITH_ITT=ON` | `INTEL_LIBITTNOTIFY64` vazia | Trace executa sem carregar a DLL auxiliar. |
| **4. OpenCV Trace ITT** | OpenCV Core com `WITH_ITT=ON` | `INTEL_LIBITTNOTIFY64=...\poc_dll.dll` | `CV_TRACE_FUNCTION`/`CV_TRACE_REGION` acionam o ITT no `opencv_core`; `DllMain` registra a carga. |
| **5. Trace sem ITT** | OpenCV Core com `WITH_ITT=OFF` | `INTEL_LIBITTNOTIFY64=...\poc_dll.dll` | Trace nao carrega a DLL auxiliar. |

### Conteudo comprobatorio gerado pela DLL de prova:
```text
[POC DLL LOADED] API=DllMain(DLL_PROCESS_ATTACH) | Horario: ...
[POC DLL LOADED] API=JIT Initialize() | Horario: ...
```

---

## 6. Proposta de Correção (Mitigações Recomendadas).

Para neutralizar a vulnerabilidade CWE-427 sem quebrar a funcionalidade legítima do VTune Profiler:

### Abordagem 1: Restrição por Diretórios Seguros (Allowlist de Caminhos).
Em vez de aceitar qualquer caminho absoluto, exigir que a DLL esteja localizada em um diretório oficial do Intel VTune (ex: dentro de `Program Files` ou `Program Files (x86)`):
```c
static int isTrustedProfilerPath(const char* path)
{
    char programFiles[MAX_PATH];
    if (GetEnvironmentVariableA("ProgramFiles", programFiles, MAX_PATH)) {
        if (_strnicmp(path, programFiles, strlen(programFiles)) == 0)
            return 1;
    }
    return 0; // Rejeita qualquer caminho fora de pastas protegidas do sistema
}
```

### Abordagem 2: Uso de Flags Seguras da API Moderna do Windows.
Substituir a flag perigosa `LOAD_WITH_ALTERED_SEARCH_PATH` por flags de mitigação seguras introduzidas pela Microsoft (`KB2533623`):
```c
m_libHandle = LoadLibraryExA(dllName, NULL, LOAD_LIBRARY_SEARCH_SYSTEM32 | LOAD_LIBRARY_SEARCH_USER_DIRS);
```

### Abordagem 3: Opção de Build para Desativação Estática.
Permitir que usuários do OpenCV desabilitem o carregamento dinâmico do agente JIT via flag de compilação CMake:
```cmake
# No CMakeLists.txt do OpenCV:
option(OPENCV_ENABLE_ITT_DYNAMIC_PROFILER "Permite carregamento dinamico de agentes de profiling ITT" OFF)
```
Caso `OFF`, fixar `loadiJIT_Funcs()` para retornar sempre `0`, eliminando completamente o vetor de injeção em ambientes de produção.

## 8. Critérios para Validação da Correção (Patch).

Quando um patch de correção for aplicado em `3rdparty/ittnotify/src/ittnotify/jitprofiling.c` (ex: validação com allowlist de diretórios seguros como `Program Files\Intel...`, verificação de integridade ou desabilitação de carregamento dinâmico não seguro por padrão):

| Cenário de Teste | Antes da Correção (Vulnerável) | Após a Correção (Seguro) |
| :--- | :--- | :--- |
| `INTEL_JIT_PROFILER64=C:\qualquer\poc_dll.dll` | DLL carregada e executada (Retorno 1, arquivo criado) | **Bloqueado** (Retorno 0, nenhum arquivo criado) |
| Caminho relativo (`.\poc_dll.dll`) | Pode carregar dependendo do diretório de trabalho | **Bloqueado** |
| Variável não definida | Retorno 0, comportamento padrão | Retorno 0, comportamento padrão |
| DLL legítima assinada em diretório do sistema | Carrega normalmente | Carrega normalmente |

### 4.2. A Biblioteca de Prova: `poc_dll.c`
Uma biblioteca benigna que comprova a injeção sem riscos de segurança:
* Em **`DllMain(DLL_PROCESS_ATTACH)`** (Windows) ou **`__attribute__((constructor))`** (Linux):
  - Ao ser carregada na memória do processo via `LoadLibraryExA`, escreve uma mensagem com timestamp no arquivo `POC_DLL_INJECTION_PROOF.txt`.
* Exporta **`Initialize()`**:
  - Chamada pelo `loadiJIT_Funcs()` logo após a carga da DLL.
  - Retorna `1` (`iJIT_SAMPLING_ON`), ativando o profiling no executável.
* Exporta **`NotifyEvent()`**:
  - Recebe os eventos JIT disparados e retorna `1` (sucesso).

#### B. Pelo VS Code
Configure o projeto com **CMake: Configure**, escolha um kit compativel com a
build do OpenCV e compile com **Ctrl+Shift+B** (alvo padrao `sample`). Para
executar a matriz de testes no Windows, rode `scripts\poc_test.bat` depois de
compilar. O caminho da build e configuravel por CMake Tools.

## 7. Debugging.
1. **No Teste 1 (Baseline)**:
   - A variável `INTEL_JIT_PROFILER64` não está definida.
   - `loadiJIT_Funcs()` falha silenciosamente ao não encontrar o agente.
   - Todos os eventos retornam `0`.
   - O arquivo `POC_DLL_INJECTION_PROOF.txt` **não existe**.

2. **No Teste 2 (Injeção via Variável de Ambiente)**:
   - A variável `INTEL_JIT_PROFILER64` aponta para o caminho da DLL (`poc_dll.dll`).
   - `isValidAbsolutePath()` valida apenas o prefixo de drive (`C:\`).
   - `LoadLibraryExA()` carrega a DLL no processo do executável.
   - O sistema operacional chama `DllMain` com a razão `DLL_PROCESS_ATTACH`, disparando o primeiro log.
   - O `loadiJIT_Funcs()` obtém o ponteiro de `Initialize()` e o chama, disparando o segundo log.
   - O status `iJIT_IsProfilingActive()` muda para `1` (`iJIT_SAMPLING_ON`).
   - Todos os retornos passam a ser `1` (sucesso).
   - O arquivo de auditoria `POC_DLL_INJECTION_PROOF.txt` é gerado, comprovando a vulnerabilidade.

---

# Análise Técnica de Segurança: CWE-427 no Subsistema Intel ITT (OpenCV)

Este documento aprofunda o mecanismo de funcionamento, a análise técnica das flags do Windows e o vetor de vulnerabilidade **CWE-427 (*Uncontrolled Search Path Element*)** no suporte ao Intel ITT (*Instrumentation and Tracing Technology*) integrado ao OpenCV.



## 2. A Incoerência da Linkagem Direta de `ittnotify.lib` vs Teste Real da `opencv_core.dll`

### 2.1. O Problema da Abordagem Inicial (Linkagem com `ittnotify.lib`)
Em protótipos iniciais ou testes isolados, o executável cliente linkava diretamente contra `ittnotify.lib` e chamava `iJIT_NotifyEvent()`. Isso causava duas anomalias técnicas graves:
1. **O executável é quem executava o carregamento, não a biblioteca do OpenCV:**
   - O código de `jitprofiling.c` era copiado para dentro do próprio `.exe`.
   - Quem lia a variável `INTEL_JIT_PROFILER64` e chamava `LoadLibraryExA` era o processo principal, sem qualquer participação da `opencv_core.dll`.
2. **Falsa sensação de teste com `-DWITH_ITT=OFF`:**
   - Se o OpenCV fosse compilado sem suporte a ITT (`cmake -DWITH_ITT=OFF`), a `opencv_core510.dll` não possuía nenhum suporte a ITT.
   - Porém, se `ittnotify.lib` tivesse sobrado de um build anterior, o `.exe` continuava carregando a DLL maliciosa, criando a ilusão de que desativar a flag no OpenCV não mitigava o problema!
   - E se o build estivesse limpo, o linker falhava (`LNK1181: cannot open input file 'ittnotify.lib'`), pois clientes externos normais do OpenCV **nunca** possuem acesso a bibliotecas internas de `3rdparty`.

### 2.2. A Abordagem Real e Fiel (Testando diretamente a `opencv_core.dll`)
Para validar com 100% de precisão o comportamento real da DLL do OpenCV:
- O executável cliente (`sample.exe`) linka contra o OpenCV Core e a biblioteca ITT JIT.
- Ele utiliza macros públicas de instrumentação do OpenCV, como `CV_TRACE_FUNCTION()` ou `CV_TRACE_REGION()`.
- O subsistema `trace.cpp` dentro da **`opencv_core510.dll`** é quem assume o controle:
  - Se OpenCV foi compilado com **`WITH_ITT=ON`**: `opencv_core510.dll` lê **`INTEL_LIBITTNOTIFY64`** e invoca `LoadLibraryA(lib_name)`. A vulnerabilidade ocorre **dentro da DLL oficial do OpenCV**.
  - Se OpenCV foi compilado com **`-DWITH_ITT=OFF`**: o código de trace não embute o ITT, `INTEL_LIBITTNOTIFY64` é completamente ignorada e **nenhuma biblioteca arbitrária é carregada**, comprovando que a flag do CMake mitiga a vulnerabilidade com eficácia!

---

## 3. Como é Feita a Troca da DLL em Cada Subsistema

### 3.1. Vetor Nativo do OpenCV: `opencv_core510.dll` (`ittnotify_static.c`)
No arquivo `3rdparty/ittnotify/src/ittnotify/ittnotify_static.c`:
1. Quando a aplicação chama qualquer função instrumentada (`CV_TRACE_FUNCTION()`):
   ```cpp
   // modules/core/src/trace.cpp
   domain = __itt_domain_create("OpenCVTrace");
   ```
2. O ITT busca o nome da biblioteca coletora através da função `__itt_get_lib_name()`:
   ```c
   // ittnotify_static.c: linha 1260
   static const char* __itt_get_lib_name(void)
   {
       const char* lib_name = __itt_get_env_var(ITT_TO_STR(LIB_VAR_NAME));
       return lib_name;
   }
   ```
   Onde `LIB_VAR_NAME` é resolvido como `"INTEL_LIBITTNOTIFY64"` (ou `"INTEL_LIBITTNOTIFY32"` em 32-bit).
3. Na função `init_ittlib()` (linha 1503):
   ```c
   _N_(_ittapi_global).lib = __itt_load_lib(lib_name);
   ```
   No Windows, a macro `__itt_load_lib(name)` é expandida para:
   ```c
   #define __itt_load_lib(name) LoadLibraryA(name)
   ```
4. O Windows executa imediatamente o ponto de entrada `DllMain(DLL_PROCESS_ATTACH)` da DLL informada na variável de ambiente no contexto do processo OpenCV.

---

### 3.2. Vetor Estático do 3rdparty: `jitprofiling.c`
No arquivo `3rdparty/ittnotify/src/ittnotify/jitprofiling.c`:
1. Quando um evento JIT é disparado (`iJIT_NotifyEvent`):
2. A função `loadiJIT_Funcs()` lê a variável `NEW_DLL_ENVIRONMENT_VAR` (`INTEL_JIT_PROFILER64`):
   ```c
   dNameLength = GetEnvironmentVariableA(NEW_DLL_ENVIRONMENT_VAR, NULL, 0);
   ...
   GetEnvironmentVariableA(NEW_DLL_ENVIRONMENT_VAR, dllName, dNameLength);
   ```
3. Validação frágil com `isValidAbsolutePath()` (apenas testa se começa com `X:\` ou `\\`).
4. Carregamento com flag perigosa:
   ```c
   m_libHandle = LoadLibraryExA(dllName, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
   ```

---

## 4. Análise de Risco: A Flag `LOAD_WITH_ALTERED_SEARCH_PATH`

A chamada em `jitprofiling.c` utiliza explicitamente a flag `LOAD_WITH_ALTERED_SEARCH_PATH` (0x00000008).

### 4.1. O Que Essa Flag Faz?
De acordo com a [documentação técnica da Microsoft](https://learn.microsoft.com/windows/win32/api/libloaderapi/nf-libloaderapi-loadlibraryexa):
- O diretório onde a DLL alvo reside **substitui** o diretório do executável como o **primeiro local pesquisado** para resolver todas as dependências daquela DLL.
- Se a DLL carregar recursivamente outras bibliotecas de sistema, o Windows buscará primeiro nessa pasta controlada pelo usuário.

### 4.2. Por Que Isso Agrava a Vulnerabilidade?
1. **DLL Planting / Side-Loading Amplificado**: Se um invasor puder apontar a variável para `C:\Users\Public\poc.dll`, ele pode colocar na mesma pasta arquivos clonados de sistema (ex: `version.dll`, `uxtheme.dll`). O Windows carregará as dependências da pasta pública antes de consultar o `System32`.
2. **Advertência Explícita da Microsoft**:
   > *"Do not use `LOAD_WITH_ALTERED_SEARCH_PATH` with relative paths or untrusted directories. Doing so can cause the application to load an unintended DLL, resulting in security vulnerabilities."*

---

## 5. Por Que a Validação `isValidAbsolutePath()` Falha?

No arquivo `jitprofiling.c`:
```c
static int isValidAbsolutePath(char *path, size_t maxPathLength)
{
    if (pathLength > 2)
    {
        if (isalpha(path[0]) && path[1] == ':' && path[2] == '\\')
            return 1;
        else if (path[0] == '\\' && path[1] == '\\')
            return 1;
    }
    return 0;
}
```

### Falhas Críticas:
1. **Não restringe diretórios com permissão de escrita de usuários locais comuns**:
   Caminhos como `C:\Users\Usuario\poc.dll`, `C:\Temp\poc.dll` ou `C:\Users\Public\poc.dll` passam sem restrição.
2. **Aceita caminhos de rede UNC (`\\servidor\compartilhamento`)**:
   A condição `path[0] == '\\' && path[1] == '\\'` permite que a biblioteca seja carregada diretamente de um servidor remoto SMB não confiável na rede local ou internet.
3. **Não valida assinatura digital (Authenticode)**:
   Qualquer binário não assinado é aceito e executado.

---

## 6. Resultados Comparativos dos Testes Práticos

A tabela a seguir resume o comportamento determinístico observado nos testes de execução:

| Cenário de Teste | Configuração do OpenCV | Variável Definida | Resultado Observado |
| :--- | :--- | :--- | :--- |
| **1. Baseline Seguro** | Qualquer | Nenhuma variável definida | Nenhuma DLL externa é carregada. Funcionamento 100% normal. |
| **2. Injeção via `opencv_core.dll`** | `WITH_ITT=ON` | `INTEL_LIBITTNOTIFY64=bin\poc_dll.dll` | **Vulnerável**: A própria `opencv_core510.dll` executa `LoadLibraryA`. `DllMain` roda imediatamente e gera o arquivo de prova. |
| **3. Mitigação por Build Flag** | `-DWITH_ITT=OFF` | `INTEL_LIBITTNOTIFY64=bin\poc_dll.dll` | **Protegido**: A `opencv_core510.dll` ignora completamente a variável. Nenhum arquivo de prova é criado. |

---

## 7. Recomendações de Mitigação e Correção

### Para Usuários e Desenvolvedores de Aplicações OpenCV:
1. **Desabilitar o ITT na compilação do OpenCV**:
   ```bash
   cmake -DWITH_ITT=OFF ...
   ```
   Essa é a mitigação mais simples e eficaz para ambientes que não utilizam o Intel VTune Profiler em produção.

### Para Mantenedores do OpenCV e da Intel:
1. **Restrição por Diretórios Protegidos (Allowlist de Caminhos)**:
   Exigir que a DLL de profiling resida exclusivamente em pastas administrativas seguras (`%ProgramFiles%\Intel\VTune...`):
   ```c
   static int isTrustedProfilerPath(const char* path) {
       char pf[MAX_PATH];
       if (GetEnvironmentVariableA("ProgramFiles", pf, MAX_PATH)) {
           if (_strnicmp(path, pf, strlen(pf)) == 0) return 1;
       }
       return 0;
   }
   ```
2. **Utilizar Flags de Carregamento Seguro da API Moderna do Windows**:
   Em substituição a `LOAD_WITH_ALTERED_SEARCH_PATH`:
   ```c
   m_libHandle = LoadLibraryExA(dllName, NULL, LOAD_LIBRARY_SEARCH_SYSTEM32 | LOAD_LIBRARY_SEARCH_USER_DIRS);
   ```
3. **Validar Assinatura Digital da DLL (Authenticode)**:
   Verificar através de `WinVerifyTrust()` se o binário carregado possui assinatura digital válida da Intel antes de invocar `DllMain` ou funções exportadas.

# PoC (JIT Profiling Intel ITT).

Este documento descreve detalhadamente tudo o que foi implementado, como os objetos e binários são gerados, como o teste determinístico funciona e como executar a validação da vulnerabilidade **CWE-427** (*Uncontrolled Search Path Element* / carregamento de DLL não confiável via variável de ambiente) no módulo `jitprofiling.c` do OpenCV.

> Para a análise técnica profunda sobre a flag do Windows `LOAD_WITH_ALTERED_SEARCH_PATH`, o fluxo de troca da DLL e as diretrizes de segurança da Microsoft, consulte o documento dedicado: **[SECURITY.md](SECURITY.md)**.

---

## 1. Resumo do Vetor de Vulnerabilidade

### Localização no Código do OpenCV
* **Arquivo **: `3rdparty/ittnotify/src/ittnotify/jitprofiling.c`
* **Função **: `loadiJIT_Funcs()` (chamada internamente por `iJIT_NotifyEvent` e `iJIT_IsProfilingActive`)

### Causa Raiz
No Windows (64-bit), a macro `NEW_DLL_ENVIRONMENT_VAR` é definida como `"INTEL_JIT_PROFILER64"` (e `"INTEL_JIT_PROFILER32"` em 32-bit):
```c
dNameLength = GetEnvironmentVariableA(NEW_DLL_ENVIRONMENT_VAR, NULL, 0);
if (dNameLength) {
    ...
    envret = GetEnvironmentVariableA(NEW_DLL_ENVIRONMENT_VAR, dllName, dNameLength);
    if (envret && isValidAbsolutePath(dllName, dNameLength)) {
        m_libHandle = LoadLibraryExA(dllName, NULL, LOAD_WITH_ALTERED_SEARCH_PATH);
    }
}
```
A função `isValidAbsolutePath()` apenas verifica se a string começa com `X:\` ou `\\`. Ela **não restringe**:
1. Quem é o proprietário do arquivo ou as permissões do diretório.
2. Se o caminho pertence a uma pasta do sistema confiável (ex: `System32` ou pasta oficial do Intel VTune).
3. Se a DLL é assinada digitalmente.

Consequentemente, qualquer usuário ou processo com privilégios locais pode definir a variável de ambiente `INTEL_JIT_PROFILER64` apontando para qualquer DLL arbitrária. Assim que qualquer evento de profiling JIT for acionado, o processo carrega a biblioteca via `LoadLibraryExA()`, executando imediatamente o código de inicialização (`DllMain` / `DLL_PROCESS_ATTACH`) no contexto do processo da aplicação.

---

## 2. Mapa dos Binários e Bibliotecas Compiladas do OpenCV

Para compilar o sample e gerar o executável de teste sem depender de instalação global, foram utilizados os artefatos já compilados no diretório `build` do repositório:

| Arquivo Gerado | Caminho Completo | Papel no Processo |
| :--- | :--- | :--- |
| **`opencv_core510.dll`** | `<build-dir>\bin\opencv_core510.dll` | Biblioteca de execução em runtime do OpenCV Core |
| **`opencv_core510.lib`** | `build\lib\Release\opencv_core510.lib` | Biblioteca de importação usada pelo Linker (`link.exe`) |
| **`ittnotify.lib`** | `build\3rdparty\lib\Release\ittnotify.lib` | Biblioteca estática que contém `iJIT_NotifyEvent`, `loadiJIT_Funcs` e `iJIT_IsProfilingActive` |
| **`jitprofiling.h`** | `3rdparty\ittnotify\include\jitprofiling.h` | Header com declarações dos eventos, structs e protótipos |
| **Headers OpenCV** | `include\` e `modules\core\include\` | Headers públicos do OpenCV |
| **Config Módulos** | `build\opencv2\opencv_modules.hpp` | Header gerado pelo CMake contendo as diretivas dos módulos ativos |

---

## 4. Como Funcionam os Componentes do Teste

### 4.1. O Executável: `itt_jit_trigger.cpp`
Diferente de testes heurísticos que tentam acionar profiling indiretamente através de filtros de imagem, este sample chama **diretamente** as APIs públicas do ITT JIT.

* **Evento 1 (`METHOD_LOAD_FINISHED` com `iJIT_Method_Load`)**:
  - Primeira chamada que aciona o `loadiJIT_Funcs()`.
  - É aqui que a variável `INTEL_JIT_PROFILER64` é lida e a DLL externa é carregada.
* **Evento 2 (`METHOD_LOAD_FINISHED` com dados adicionais)**:
  - Testa a passagem de dados de método (endereço de carga fictício `0x1000`, tamanho `128`).
  - Confirma que chamadas subsequentes reutilizam o handle já carregado (`static int bDllWasLoaded = 1`).
* **Evento 3 (`METHOD_LOAD_FINISHED_V2`)**:
  - Testa o registro de módulos dinâmicos (suporte a nomes de módulo customizados).
* **Evento 4 (`METHOD_UNLOAD_START`)**:
  - Testa o evento de descarregamento de método em tempo de execução.
* **Evento 5 (`iJIT_IsProfilingActive()`)**:
  - Consulta a flag de status retornada pela função `Initialize()` da biblioteca de profiling.
* **Evento 6 (`SHUTDOWN`)**:
  - Notifica o encerramento do agente de profiling.
* **Instanciação `cv::Mat`**:
  - Garante o vínculo efetivo com o runtime `opencv_core510.dll`.
