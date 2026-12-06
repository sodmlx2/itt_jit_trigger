#include <cstring>
#include <iostream>

#include <jitprofiling.h>

void runJitExample()
{
#if ITT_ARCH_BITS == 32
    const char* profilerVariable = "INTEL_JIT_PROFILER32";
#else
    const char* profilerVariable = "INTEL_JIT_PROFILER64";
#endif
    std::cout << "\n=== Intel ITT JIT Profiling ===\n";

    if (iJIT_IsProfilingActive() != iJIT_SAMPLING_ON) {
        std::cout << "Nenhum agente JIT foi encontrado ou o profiling esta inativo.\n"
                  << "Defina " << profilerVariable
                  << " para o caminho do agente e tente novamente.\n";
        return;
    }

    iJIT_Method_Load methodData;
    std::memset(&methodData, 0, sizeof(methodData));
    methodData.method_id = 1;
    methodData.method_name = const_cast<char*>("MetodoExemplo_JIT");
    methodData.method_load_address = reinterpret_cast<void*>(0x1000);
    methodData.method_size = 128;

    const int result = iJIT_NotifyEvent(
        iJVM_EVENT_TYPE_METHOD_LOAD_FINISHED, &methodData);
    std::cout << "METHOD_LOAD_FINISHED enviado. Retorno: " << result << '\n';

    unsigned int methodId = methodData.method_id;
    const int unloadResult = iJIT_NotifyEvent(
        iJVM_EVENT_TYPE_METHOD_UNLOAD_START, &methodId);
    std::cout << "METHOD_UNLOAD_START enviado. Retorno: " << unloadResult << '\n';

    iJIT_NotifyEvent(iJVM_EVENT_TYPE_SHUTDOWN, NULL);
}
