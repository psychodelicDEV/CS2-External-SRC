#pragma once
#include <Windows.h>
#include <chrono>
#include <cstdio>

namespace dbg {
    // Mede tempo em microssegundos
    class Timer {
        std::chrono::high_resolution_clock::time_point t0;
    public:
        Timer() : t0(std::chrono::high_resolution_clock::now()) {}
        long long us() const {
            auto t1 = std::chrono::high_resolution_clock::now();
            return std::chrono::duration_cast<std::chrono::microseconds>(t1 - t0).count();
        }
    };
}