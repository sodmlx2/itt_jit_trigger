#include <iostream>
#include <cstdlib>

#include <opencv2/core.hpp>
#include <opencv2/core/utils/trace.hpp>

namespace {

void traceExample()
{
    CV_TRACE_FUNCTION();

    const cv::Mat matrix = cv::Mat::eye(4, 4, CV_32FC1) * 2.5f;
    std::cout << "Traco da matriz: " << cv::trace(matrix)[0] << '\n';
}

}

void runCvTraceExample()
{
#if ITT_ARCH_BITS == 32
    const char* ittLibraryVariable = "INTEL_LIBITTNOTIFY32";
#else
    const char* ittLibraryVariable = "INTEL_LIBITTNOTIFY64";
#endif
    std::cout << "\n=== OpenCV Trace ===\n"
              << "Versao do OpenCV: " << CV_VERSION << '\n';
    const char* ittLibrary = std::getenv(ittLibraryVariable);
    std::cout << ittLibraryVariable << ": "
              << (ittLibrary && *ittLibrary ? ittLibrary : "(nao definida)") << '\n'
              << "O carregamento ITT do OpenCV depende de WITH_ITT=ON.\n";

    traceExample();

    {
        CV_TRACE_REGION("regiao_customizada_teste");
        const cv::Mat matrix = cv::Mat::zeros(10, 10, CV_8UC1);
        std::cout << "Regiao customizada concluida. Dimensoes: "
                  << matrix.cols << "x" << matrix.rows << '\n';
    }
}
