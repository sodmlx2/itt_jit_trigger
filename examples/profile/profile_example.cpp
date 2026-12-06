#include <chrono>
#include <iostream>

#include <opencv2/core.hpp>

void runProfileExample()
{
    std::cout << "\n=== OpenCV Performance Profile ===\n";

    cv::Mat input(1200, 1600, CV_32FC1, cv::Scalar(1.25f));
    cv::Mat output;
    const int iterations = 100;

    const std::chrono::steady_clock::time_point start =
        std::chrono::steady_clock::now();
    for (int i = 0; i < iterations; ++i) {
        cv::multiply(input, cv::Scalar(1.001f), output);
    }
    const std::chrono::steady_clock::time_point finish =
        std::chrono::steady_clock::now();

    const double elapsedMs =
        std::chrono::duration<double, std::milli>(finish - start).count();
    std::cout << "Operacao: multiplicacao de matriz " << input.cols << "x"
              << input.rows << '\n'
              << "Iteracoes: " << iterations << '\n'
              << "Tempo total: " << elapsedMs << " ms\n"
              << "Media: " << elapsedMs / iterations << " ms/iteracao\n"
              << "Valor de verificacao: " << output.at<float>(0, 0) << '\n';
}
