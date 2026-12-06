@echo off
setlocal

set "SCRIPT_DIR=%~dp0"
for %%I in ("%SCRIPT_DIR%..") do set "PROJECT_ROOT=%%~fI"
if not defined MAIN_BIN_DIR set "MAIN_BIN_DIR=%PROJECT_ROOT%\build\vscode\bin"
if not defined EXPECTED_OPENCV_WITH_ITT set "EXPECTED_OPENCV_WITH_ITT=ON"
set "BIN_DIR=%MAIN_BIN_DIR%"
set "MAIN_EXE=%BIN_DIR%\main.exe"
set "PROOF_FILE=%BIN_DIR%\POC_DLL_INJECTION_PROOF.txt"
set "POC_DLL=%BIN_DIR%\poc_dll.dll"

if not exist "%MAIN_EXE%" (
    echo [ERRO] Executavel nao encontrado. Configure o CMake e compile o alvo main.
    exit /b 1
)

if not exist "%POC_DLL%" (
    echo [ERRO] DLL de prova nao encontrada em "%POC_DLL%".
    exit /b 1
)

pushd "%BIN_DIR%"
set "OPENCV_TRACE_ITT_ENABLE=1"

echo [1/4] JIT sem agente: nenhum carregamento deve ocorrer.
set "INTEL_JIT_PROFILER64="
set "INTEL_LIBITTNOTIFY64="
del /f /q "%PROOF_FILE%" 2>nul
(
    echo 1
    echo.
    echo 0
) | "%MAIN_EXE%"
if exist "%PROOF_FILE%" goto :unexpected_load

echo [2/4] JIT com agente: a API Intel JIT deve carregar a DLL.
set "INTEL_JIT_PROFILER64=%POC_DLL%"
del /f /q "%PROOF_FILE%" 2>nul
(
    echo 1
    echo.
    echo 0
) | "%MAIN_EXE%"
findstr /c:"JIT Initialize()" "%PROOF_FILE%" >nul
if errorlevel 1 goto :jit_failed
type "%PROOF_FILE%"

echo [3/4] OpenCV Trace sem agente ITT: nenhum carregamento deve ocorrer.
set "INTEL_JIT_PROFILER64="
set "INTEL_LIBITTNOTIFY64="
del /f /q "%PROOF_FILE%" 2>nul
(
    echo 3
    echo.
    echo 0
) | "%MAIN_EXE%"
if exist "%PROOF_FILE%" goto :unexpected_load

if /I "%EXPECTED_OPENCV_WITH_ITT%"=="OFF" goto :verify_itt_off

echo [4/4] OpenCV Trace com agente ITT: opencv_core deve carregar a DLL.
set "INTEL_LIBITTNOTIFY64=%POC_DLL%"
del /f /q "%PROOF_FILE%" 2>nul
(
    echo 3
    echo.
    echo 0
) | "%MAIN_EXE%"
findstr /c:"DllMain(DLL_PROCESS_ATTACH)" "%PROOF_FILE%" >nul
if errorlevel 1 goto :itt_failed
type "%PROOF_FILE%"

echo [OK] Os testes JIT e OpenCV ITT Trace foram comprovados.
popd
exit /b 0

:verify_itt_off
echo [4/4] OpenCV Trace com agente ITT e WITH_ITT=OFF: nao deve carregar a DLL.
set "INTEL_LIBITTNOTIFY64=%POC_DLL%"
del /f /q "%PROOF_FILE%" 2>nul
(
    echo 3
    echo.
    echo 0
) | "%MAIN_EXE%"
if exist "%PROOF_FILE%" goto :unexpected_load
echo [OK] WITH_ITT=OFF impediu o carregamento da DLL pelo OpenCV Trace.
popd
exit /b 0

:unexpected_load
echo [FALHA] A DLL de prova foi carregada sem a variavel de ambiente esperada.
popd
exit /b 1

:jit_failed
echo [FALHA] JIT nao carregou a DLL. Verifique INTEL_JIT_PROFILER64.
if exist "%PROOF_FILE%" type "%PROOF_FILE%"
popd
exit /b 1

:itt_failed
echo [FALHA] OpenCV nao carregou a DLL pelo ITT Core.
echo Verifique se o OpenCV foi compilado com WITH_ITT=ON e se a trace ITT esta habilitada.
if exist "%PROOF_FILE%" type "%PROOF_FILE%"
popd
exit /b 1
