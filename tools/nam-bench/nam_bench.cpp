// SPDX-License-Identifier: AGPL-3.0-or-later
//
// Measures what Neural Amp Modeler captures cost before Ghostnote adopts them:
// processor time per second of audio at several block sizes, load and
// prepare time, file size, and (in the heap build) the memory a loaded model
// holds and whether processing allocates once the model is prepared.
// Not part of Ghostnote's build; see README.md.

#include <algorithm>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <filesystem>
#include <memory>
#include <string>
#include <vector>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#if defined(NAM_BENCH_HEAP)
#include <crtdbg.h>
#endif

#include "CDSPResampler.h"
#include "NAM/activations.h"
#include "NAM/dsp.h"
#include "NAM/get_dsp.h"
#include "NAM/slimmable.h"

namespace {

using Clock = std::chrono::steady_clock;

// ---------------------------------------------------------------- heap probe
// The heap build links the debug C runtime so that every malloc and operator
// new (Eigen calls malloc directly) passes through an allocation hook.

#if defined(NAM_BENCH_HEAP)
volatile long long g_allocations = 0;
volatile long long g_frees = 0;

int allocation_hook(int type, void*, size_t, int block, long, const unsigned char*, int) {
    if (block == _CRT_BLOCK) {
        return TRUE;
    }
    if (type == _HOOK_ALLOC || type == _HOOK_REALLOC) {
        ++g_allocations;
    } else if (type == _HOOK_FREE) {
        ++g_frees;
    }
    return TRUE;
}

long long live_bytes() {
    _CrtMemState state;
    _CrtMemCheckpoint(&state);
    return static_cast<long long>(state.lSizes[_NORMAL_BLOCK] + state.lSizes[_CLIENT_BLOCK]);
}
#endif

// ---------------------------------------------------------------- the thread

// Runs the measuring thread on one core of the wanted efficiency class
// ("max": a performance core, "min": the most efficient one) at high
// priority, as an audio thread would run.
void place_thread(const std::string& cpu_class) {
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_HIGHEST);
    if (cpu_class == "any") {
        return;
    }
    ULONG length = 0;
    GetSystemCpuSetInformation(nullptr, 0, &length, GetCurrentProcess(), 0);
    std::vector<unsigned char> buffer(length);
    auto* info = reinterpret_cast<SYSTEM_CPU_SET_INFORMATION*>(buffer.data());
    if (!GetSystemCpuSetInformation(info, length, &length, GetCurrentProcess(), 0)) {
        return;
    }
    int lowest = 255, highest = -1;
    for (ULONG offset = 0; offset < length;) {
        auto* item = reinterpret_cast<SYSTEM_CPU_SET_INFORMATION*>(buffer.data() + offset);
        lowest = std::min<int>(lowest, item->CpuSet.EfficiencyClass);
        highest = std::max<int>(highest, item->CpuSet.EfficiencyClass);
        offset += item->Size;
    }
    const int wanted = cpu_class == "min" ? lowest : highest;
    // The last core of the class: the first ones take most of the system's work.
    ULONG chosen = 0;
    int index = -1;
    for (ULONG offset = 0; offset < length;) {
        auto* item = reinterpret_cast<SYSTEM_CPU_SET_INFORMATION*>(buffer.data() + offset);
        if (item->CpuSet.EfficiencyClass == wanted) {
            chosen = item->CpuSet.Id;
            index = item->CpuSet.LogicalProcessorIndex;
        }
        offset += item->Size;
    }
    if (index >= 0) {
        SetThreadSelectedCpuSets(GetCurrentThread(), &chosen, 1);
        int in_class = 0;
        for (ULONG offset = 0; offset < length;) {
            auto* item = reinterpret_cast<SYSTEM_CPU_SET_INFORMATION*>(buffer.data() + offset);
            in_class += item->CpuSet.EfficiencyClass == wanted;
            offset += item->Size;
        }
        std::printf("# %d logical processors in that class\n", in_class);
        std::printf("# thread on logical processor %d, efficiency class %d (classes %d..%d)\n",
                    index, wanted, lowest, highest);
    }
}

// ---------------------------------------------------------------- the signal

// A plucked low E with its harmonics, struck again every half second, near
// the level a DI guitar reaches a capture's input (about -18 dBFS RMS).
std::vector<float> guitar_like(int frames, double rate) {
    std::vector<float> out(static_cast<size_t>(frames));
    const double pi = 3.14159265358979323846;
    unsigned state = 12345;
    for (int i = 0; i < frames; ++i) {
        const double t = std::fmod(i / rate, 0.5);
        const double decay = std::exp(-6.0 * t);
        double value = 0.0;
        for (int h = 1; h <= 8; ++h) {
            value += std::sin(2.0 * pi * 82.41 * h * (i / rate)) / h;
        }
        state = state * 1664525u + 1013904223u;
        const double noise = (static_cast<double>(state >> 8) / 16777216.0 - 0.5) * 0.002;
        out[static_cast<size_t>(i)] = static_cast<float>(0.12 * decay * value + noise);
    }
    return out;
}

double median(std::vector<double> values) {
    std::sort(values.begin(), values.end());
    const size_t n = values.size();
    return n % 2 ? values[n / 2] : 0.5 * (values[n / 2 - 1] + values[n / 2]);
}

struct Options {
    std::vector<int> blocks{64, 128, 256, 512};
    int repetitions = 60;
    int loads = 10;
    std::string cpu_class = "max";
    bool resample = true;
    double slim = -1.0;
};

// ---------------------------------------------------------------- one model

std::unique_ptr<nam::DSP> load(const std::filesystem::path& path, double slim) {
    auto model = nam::get_dsp(path, nam::DspLoadOptions{.prewarm = false});
    if (slim >= 0.0) {
        if (auto* slimmable = dynamic_cast<nam::SlimmableModel*>(model.get())) {
            slimmable->SetSlimmableSize(slim);
        }
    }
    return model;
}

// Time of one second of 48 kHz audio, in seconds, for each repetition.
std::vector<double> time_model(nam::DSP& model, int block, int repetitions,
                               const std::vector<float>& signal, long long* allocations) {
    model.Reset(48000.0, block);
    std::vector<float> output(static_cast<size_t>(block));
    const int blocks_per_second = (48000 + block - 1) / block;
    const double scale = 48000.0 / (static_cast<double>(blocks_per_second) * block);
    size_t position = 0;
    auto run_one_second = [&] {
        for (int b = 0; b < blocks_per_second; ++b) {
            if (position + static_cast<size_t>(block) > signal.size()) {
                position = 0;
            }
            float* in = const_cast<float*>(signal.data() + position);
            float* out = output.data();
            model.process(&in, &out, block);
            position += static_cast<size_t>(block);
        }
    };
    run_one_second(); // warm the caches
    std::vector<double> seconds;
    seconds.reserve(static_cast<size_t>(repetitions));
#if defined(NAM_BENCH_HEAP)
    const long long before = g_allocations + g_frees;
#endif
    for (int r = 0; r < repetitions; ++r) {
        const auto start = Clock::now();
        run_one_second();
        seconds.push_back(std::chrono::duration<double>(Clock::now() - start).count() * scale);
    }
#if defined(NAM_BENCH_HEAP)
    *allocations = g_allocations + g_frees - before;
#else
    *allocations = -1;
#endif
    return seconds;
}

// The same around a 44.1 kHz song: up to 48 kHz, the model, back down; with
// model == nullptr, the two resamplers alone.
std::vector<double> time_resampled(nam::DSP* model, int block, int repetitions,
                                   long long* allocations) {
    r8b::CDSPResampler24 up(44100.0, 48000.0, block);
    const int max_mid = up.getMaxOutLen(block);
    r8b::CDSPResampler24 down(48000.0, 44100.0, max_mid);
    if (model) {
        model->Reset(48000.0, max_mid);
    }
    const std::vector<float> signal = guitar_like(44100 * 4, 44100.0);
    std::vector<double> in(static_cast<size_t>(block)), mid(static_cast<size_t>(max_mid));
    std::vector<float> mid_in(static_cast<size_t>(max_mid)), mid_out(static_cast<size_t>(max_mid));
    std::vector<float> out(static_cast<size_t>(block) * 2);
    const int blocks_per_second = (44100 + block - 1) / block;
    const double scale = 44100.0 / (static_cast<double>(blocks_per_second) * block);
    size_t position = 0;
    auto run_one_second = [&] {
        for (int b = 0; b < blocks_per_second; ++b) {
            if (position + static_cast<size_t>(block) > signal.size()) {
                position = 0;
            }
            for (int i = 0; i < block; ++i) {
                in[static_cast<size_t>(i)] = signal[position + static_cast<size_t>(i)];
            }
            position += static_cast<size_t>(block);
            double* up_out = nullptr;
            const int n = up.process(in.data(), block, up_out);
            double* back = up_out;
            if (model && n > 0) {
                for (int i = 0; i < n; ++i) {
                    mid_in[static_cast<size_t>(i)] = static_cast<float>(up_out[i]);
                }
                float* pin = mid_in.data();
                float* pout = mid_out.data();
                model->process(&pin, &pout, n);
                for (int i = 0; i < n; ++i) {
                    mid[static_cast<size_t>(i)] = mid_out[static_cast<size_t>(i)];
                }
                back = mid.data();
            }
            double* down_out = nullptr;
            const int m = down.process(back, n, down_out);
            for (int i = 0; i < m && i < static_cast<int>(out.size()); ++i) {
                out[static_cast<size_t>(i)] = static_cast<float>(down_out[i]);
            }
        }
    };
    run_one_second();
    std::vector<double> seconds;
    seconds.reserve(static_cast<size_t>(repetitions));
#if defined(NAM_BENCH_HEAP)
    const long long before = g_allocations + g_frees;
#endif
    for (int r = 0; r < repetitions; ++r) {
        const auto start = Clock::now();
        run_one_second();
        seconds.push_back(std::chrono::duration<double>(Clock::now() - start).count() * scale);
    }
#if defined(NAM_BENCH_HEAP)
    *allocations = g_allocations + g_frees - before;
#else
    *allocations = -1;
#endif
    return seconds;
}

void report(const char* name, const char* what, int block, const std::vector<double>& seconds,
            long long allocations) {
    const double low = *std::min_element(seconds.begin(), seconds.end());
    std::printf("%s\t%s\t%d\t%.3f\t%.3f\t%lld\n", name, what, block, 100.0 * low,
                100.0 * median(seconds), allocations);
}

int measure(const std::filesystem::path& path, const Options& options) {
    std::string name = path.stem().string();
    if (options.slim >= 0.0) {
        name += "@" + std::to_string(options.slim).substr(0, 4);
    }
    const long long file_bytes = static_cast<long long>(std::filesystem::file_size(path));

    // Load (parse and build) and prepare (Reset with prewarm), each the
    // minimum and median of several runs.
    std::vector<double> load_s, prepare_s;
    for (int i = 0; i < options.loads; ++i) {
        const auto t0 = Clock::now();
        auto model = load(path, options.slim);
        const auto t1 = Clock::now();
        model->Reset(48000.0, 512);
        const auto t2 = Clock::now();
        load_s.push_back(std::chrono::duration<double>(t1 - t0).count());
        prepare_s.push_back(std::chrono::duration<double>(t2 - t1).count());
    }

#if defined(NAM_BENCH_HEAP)
    const long long before = live_bytes();
    auto model = load(path, options.slim);
    model->Reset(48000.0, 512);
    const long long held = live_bytes() - before;
#else
    const long long held = -1;
    auto model = load(path, options.slim);
#endif
    if (!model) {
        std::fprintf(stderr, "could not load %s\n", path.string().c_str());
        return 1;
    }
    std::printf("%s\tfile\t0\t%lld\t%.2f\t%.2f\t%.2f\t%.2f\t%lld\n", name.c_str(), file_bytes,
                1000.0 * *std::min_element(load_s.begin(), load_s.end()), 1000.0 * median(load_s),
                1000.0 * *std::min_element(prepare_s.begin(), prepare_s.end()),
                1000.0 * median(prepare_s), held);

    const std::vector<float> signal = guitar_like(48000 * 4, 48000.0);
    long long allocations = 0;
    for (int block : options.blocks) {
        const auto seconds = time_model(*model, block, options.repetitions, signal, &allocations);
        report(name.c_str(), "48k", block, seconds, allocations);
    }
    if (options.resample) {
        const auto seconds = time_resampled(model.get(), 128, options.repetitions, &allocations);
        report(name.c_str(), "44.1k", 128, seconds, allocations);
    }
    std::fflush(stdout);
    return 0;
}

} // namespace

int main(int argc, char** argv) {
    Options options;
    std::vector<std::filesystem::path> models;
    for (int i = 1; i < argc; ++i) {
        const std::string arg = argv[i];
        if (arg == "--repetitions" && i + 1 < argc) {
            options.repetitions = std::atoi(argv[++i]);
        } else if (arg == "--loads" && i + 1 < argc) {
            options.loads = std::atoi(argv[++i]);
        } else if (arg == "--cpu" && i + 1 < argc) {
            options.cpu_class = argv[++i];
        } else if (arg == "--slim" && i + 1 < argc) {
            options.slim = std::atof(argv[++i]);
        } else if (arg == "--no-resample") {
            options.resample = false;
        } else if (arg == "--blocks" && i + 1 < argc) {
            options.blocks.clear();
            for (const char* p = argv[++i]; *p;) {
                options.blocks.push_back(std::atoi(p));
                while (*p && *p != ',') {
                    ++p;
                }
                if (*p == ',') {
                    ++p;
                }
            }
        } else {
            models.emplace_back(arg);
        }
    }
    if (models.empty()) {
        std::fprintf(
            stderr,
            "usage: nam_bench [--repetitions N] [--loads N] [--cpu max|min|any] [--slim 0..1]\n"
            "                 [--blocks 64,128,256,512] [--no-resample] model.nam...\n");
        return 2;
    }
#if defined(NAM_BENCH_HEAP)
    _CrtSetAllocHook(allocation_hook);
#endif
    // As NeuralAmpModelerPlugin does; only the Tanh of the A1 models uses it.
    nam::activations::Activation::enable_fast_tanh();
    place_thread(options.cpu_class);

    std::printf("# model\tfile\t0\tbytes\tload min ms\tload median ms\tprepare min ms\tprepare "
                "median ms\theld bytes\n");
    std::printf(
        "# model\trate\tblock\tmin %% of a core\tmedian %% of a core\tallocations while timed\n");
    int status = 0;
    for (const auto& path : models) {
        status |= measure(path, options);
    }

    // Without the resampling: the two r8brain resamplers alone, 44.1 to 48 kHz and back.
    if (options.resample && options.slim < 0.0) {
        long long allocations = 0;
        const auto seconds = time_resampled(nullptr, 128, options.repetitions, &allocations);
        report("resamplers-alone", "44.1k", 128, seconds, allocations);
    }
    return status;
}
