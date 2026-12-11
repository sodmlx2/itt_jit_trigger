import os
import sys

PATTERNS = [
    b"INTEL_LIBITTNOTIFY32",
    b"INTEL_LIBITTNOTIFY64",
    b"INTEL_JIT_PROFILER32",
    b"INTEL_JIT_PROFILER64",
    b"OpenCVTrace",
    b"__itt_api_version",
    b"loadiJIT_Funcs",
]

def check_file(file_path: str):
    abs_path = os.path.abspath(file_path)
    print("=" * 70)
    print(f"Arquivo : {abs_path}")
    
    if not os.path.exists(abs_path):
        print("[ERRO] Arquivo nao encontrado.")
        print("=" * 70)
        return

    size_mb = os.path.getsize(abs_path) / (1024 * 1024)
    print(f"Tamanho : {size_mb:.2f} MB")
    print("-" * 70)
    print(f"{'Simbolo / String':<26} | {'Status':<15} | Ocorrencias")
    print("-" * 70)

    try:
        with open(abs_path, "rb") as f:
            data = f.read()

        for pat in PATTERNS:
            count = data.count(pat)
            status = "ENCONTRADO" if count > 0 else "NAO ENCONTRADO"
            print(f"{pat.decode():<26} | {status:<15} | {count}")
    except Exception as e:
        print(f"[ERRO ao ler arquivo]: {e}")

    print("=" * 70)
    print()

def main():
    script_dir = os.path.dirname(os.path.abspath(__file__))
    project_root = os.path.abspath(os.path.join(script_dir, "..", "..", ".."))
    
    if len(sys.argv) > 1:
        targets = sys.argv[1:]
    else:
        # Alvos padrao comuns no ambiente de desenvolvimento do OpenCV
        targets = [
            # DLL no diretorio bin do projeto
            os.path.join(script_dir, "..", "bin", "opencv_core510.dll"),
            # DLL gerada no build
            os.path.join(project_root, "build", "bin", "Release", "opencv_core510.dll"),
            # Biblioteca estatica ittnotify.lib
            os.path.join(project_root, "build", "3rdparty", "lib", "Release", "ittnotify.lib"),
        ]

    print("Verificador de Simbolos ITT e JIT Profiler (.dll / .lib)")
    print()

    checked_any = False
    for target in targets:
        # Se for um alvo padrao inexistente, pula silenciosamente a menos que seja o unico
        if len(sys.argv) == 1 and not os.path.exists(target):
            continue
        check_file(target)
        checked_any = True

    if not checked_any:
        print("[AVISO] Nenhum dos arquivos padrao foi encontrado.")
        print("Uso manual:")
        print("  python check_itt_symbols.py <caminho_do_arquivo.dll_ou_lib>")
        print("Exemplo:")
        print(r'  python check_itt_symbols.py ..\bin\opencv_core510.dll')
        print(r'  python check_itt_symbols.py C:\Users\marco\source\repos\opencv\build\3rdparty\lib\Release\ittnotify.lib')

if __name__ == "__main__":
    main()
