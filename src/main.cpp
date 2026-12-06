#include <iostream>
#include <limits>

void runJitExample();
void runPocExample();
void runProfileExample();
void runCvTraceExample();

int main()
{
    for (;;) {
        std::cout << "\n"
                  << "========================================\n"
                  << "       ITT / OpenCV - Examples\n"
                  << "========================================\n"
                  << "  1. Intel JIT Profiling (INTEL_JIT_PROFILER64)\n"
                  << "  2. OpenCV Performance Profile\n"
                  << "  3. OpenCV Trace / ITT Core (INTEL_LIBITTNOTIFY64)\n"
                  << "  4. PoC DLL via Intel JIT\n"
                  << "  0. Sair\n"
                  << "----------------------------------------\n"
                  << "Escolha uma opcao: ";

        int option = 0;
        if (!(std::cin >> option)) {
            if (std::cin.eof()) {
                return 0;
            }

            std::cin.clear();
            std::cin.ignore((std::numeric_limits<std::streamsize>::max)(), '\n');
            std::cout << "Entrada invalida. Digite um numero do menu.\n";
            continue;
        }

        switch (option) {
        case 0:
            std::cout << "Encerrando os exemplos.\n";
            return 0;
        case 1:
            runJitExample();
            break;
        case 2:
            runProfileExample();
            break;
        case 3:
            runCvTraceExample();
            break;
        case 4:
            runPocExample();
            break;
        default:
            std::cout << "Opcao invalida. Escolha 0, 1, 2, 3 ou 4.\n";
            break;
        }

        std::cout << "\nPressione Enter para voltar ao menu...";
        std::cin.ignore((std::numeric_limits<std::streamsize>::max)(), '\n');
        std::cin.get();
    }
}
