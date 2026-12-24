// Steady processor load: burn <threads> <busy percent> <seconds>.
#include <windows.h>
#include <chrono>
#include <cstdlib>
#include <thread>
#include <vector>
int main(int, char** v)
{
    using namespace std::chrono;
    const int threads = std::atoi(v[1]), percent = std::atoi(v[2]); const auto end = steady_clock::now() + seconds(std::atoi(v[3]));
    std::vector<std::thread> all;
    for (int i = 0; i < threads; ++i) all.emplace_back([=] {
        for (auto t = steady_clock::now(); t < end; t += 100ms) {
            while (steady_clock::now() < t + milliseconds(percent)) {}
            std::this_thread::sleep_until(t + 100ms); } });
    for (auto& t : all) t.join();
}
