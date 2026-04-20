#include <iostream>
#include <vector>
#include <chrono>
#include <numeric>

const int N = 512;

// Standard i-j-k: Poor spatial locality for Matrix B
void multiply_ijk(const std::vector<float>& A, const std::vector<float>& B, std::vector<float>& C) {
    std::fill(C.begin(), C.end(), 0.0f); // Reset C
    
    for (int i = 0; i < N; ++i) {
        for (int j = 0; j < N; ++j) {
            float sum = 0.0f;
            for (int k = 0; k < N; ++k) {
                sum += A[i * N + k] * B[k * N + j]; 
            }
            C[i * N + j] = sum;
        }
    }
}

// Interchanged i-k-j: Excellent spatial locality for both A and B
void multiply_ikj(const std::vector<float>& A, const std::vector<float>& B, std::vector<float>& C) {
    std::fill(C.begin(), C.end(), 0.0f);
    
    for (int i = 0; i < N; ++i) {
        for (int k = 0; k < N; ++k) {
            float a_ik = A[i * N + k]; // Read once, use N times
            for (int j = 0; j < N; ++j) {
                // CPU reads memory sequentially (stride-1) for both B and C
                C[i * N + j] += a_ik * B[k * N + j];
            }
        }
    }
}

int main() {
    std::vector<float> A(N * N, 1.5f);
    std::vector<float> B(N * N, 2.0f);
    std::vector<float> C(N * N, 0.0f);

    std::cout << "Benchmarking Matrix Multiplication (" << N << "x" << N << ")...\n\n";

    auto start_ijk = std::chrono::high_resolution_clock::now();
    multiply_ijk(A, B, C);
    auto end_ijk = std::chrono::high_resolution_clock::now();
    
    std::chrono::duration<double, std::milli> duration_ijk = end_ijk - start_ijk;
    
    // Prevent compiler from optimizing away the whole calculation
    float sum_ijk = std::accumulate(C.begin(), C.end(), 0.0f); 
    
    std::cout << "Standard [i-j-k] time: " << duration_ijk.count() << " ms\n";

    // --- Run i-k-j benchmark ---
    auto start_ikj = std::chrono::high_resolution_clock::now();
    multiply_ikj(A, B, C);
    auto end_ikj = std::chrono::high_resolution_clock::now();
    
    std::chrono::duration<double, std::milli> duration_ikj = end_ikj - start_ikj;

    float sum_ikj = std::accumulate(C.begin(), C.end(), 0.0f);

    std::cout << "Interchanged [i-k-j] time: " << duration_ikj.count() << " ms\n\n";


    std::cout << "Speedup: " << duration_ijk.count() / duration_ikj.count() << "x faster\n";
    

    if (sum_ijk != sum_ikj) std::cout << "Warning: Results do not match!\n";

    return 0;
}