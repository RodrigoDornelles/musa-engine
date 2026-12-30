#include <chrono>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

extern "C" {
#include "wren.h"
double musa_sin(double x) { return std::sin(x); }
double musa_cos(double x) { return std::cos(x); }
}

namespace {

constexpr const char* kScript = R"(
class Body {
  construct new(i) {
    _x = i % 100
    _y = i % 37
    _z = i % 11
    _vx = 0.5
    _vy = 0.25
    _vz = 0.125
    _life = i % 50
    _size = 1.5
    _alive = true
    _tag = null
  }
  step(dt) {
    _x = _x + _vx * dt
    _y = _y + _vy * dt
    _z = _z + _vz * dt
    _life = _life - dt
    if (_life < 0) _life = 50
  }
  x { _x }
}

class Bench {
  static setup() {
    __bodies = []
    for (i in 0...4000) __bodies.add(Body.new(i))
    __list = []
    for (i in 0...50000) __list.add(i % 1000)
    __map = {}
    for (i in 0...4000) __map[i] = i % 13
  }
  static arith() {
    var a = 0.5
    for (i in 0...100000) {
      a = (a * 1.000001 + i / 3) % 1000
      if (a > 500) a = a - 0.25
    }
    return a
  }
  static math() {
    var a = 0
    for (i in 0...30000) a = a + (i.sqrt + i.sin.abs).min(100).floor
    return a
  }
  static bodies() {
    for (frame in 0...10) {
      for (body in __bodies) body.step(0.016)
    }
    return __bodies[0].x
  }
  static lists() {
    var sum = 0
    for (pass in 0...2) {
      for (i in 0...__list.count) {
        sum = (sum + __list[i]) % 10000
        __list[i] = __list[i]
      }
    }
    return sum
  }
  static maps() {
    var sum = 0
    for (pass in 0...10) {
      for (i in 0...4000) sum = (sum + __map[i]) % 10000
    }
    return sum
  }
  static churn() {
    var last
    for (i in 0...20000) last = [i, i + 1, Body.new(i)]
    return last[0]
  }
}
)";

struct Section {
    const char* name;
    const char* signature;
};

constexpr Section kSections[] = {
    {"arith", "arith()"},   {"math", "math()"}, {"bodies", "bodies()"},
    {"lists", "lists()"},   {"maps", "maps()"}, {"churn", "churn()"},
};

double now() {
    return std::chrono::duration<double, std::milli>(std::chrono::steady_clock::now().time_since_epoch()).count();
}

long resident_kb() {
    std::FILE* file = std::fopen("/proc/self/status", "r");
    if (!file) return 0;
    long kb = 0;
    for (char line[128]; std::fgets(line, sizeof line, file);)
        if (std::strncmp(line, "VmRSS:", 6) == 0) kb = std::atol(line + 6);
    std::fclose(file);
    return kb;
}

template <class T, class Op>
double native(Op op) {
    volatile T seed = static_cast<T>(1.0000001);
    T a = seed, b = seed, c = seed, d = seed;
    const T k = seed;
    double best = 1e30;
    for (int round = 0; round < 5; ++round) {
        const double start = now();
        for (int i = 0; i < 2000000; ++i) {
            a = op(a, k);
            b = op(b, k);
            c = op(c, k);
            d = op(d, k);
        }
        best = std::fmin(best, now() - start);
    }
    volatile T sink = a + b + c + d;
    (void)sink;
    return best * 1e6 / 8000000.0;
}

void native_benchmarks() {
    const auto mul_add = [](auto a, auto k) { return a * k + k; };
    const auto divide = [](auto a, auto k) { return a / k; };
    const auto square_root = [](auto a, auto k) { return std::sqrt(a) * k; };
    std::printf("native_muladd_ns %.2f %.2f\n", native<float>(mul_add), native<double>(mul_add));
    std::printf("native_div_ns %.2f %.2f\n", native<float>(divide), native<double>(divide));
    std::printf("native_sqrt_ns %.2f %.2f\n", native<float>(square_root), native<double>(square_root));
}

void on_error(WrenVM*, WrenErrorType, const char* module, int line, const char* message) {
    std::fprintf(stderr, "%s:%d: %s\n", module ? module : "wren", line, message);
}

}

int main(int argc, char** argv) {
    if (argc > 1 && std::strcmp(argv[1], "native") == 0) {
        native_benchmarks();
        return 0;
    }
    const long before = resident_kb();
    WrenConfiguration config;
    wrenInitConfiguration(&config);
    config.errorFn = on_error;
    WrenVM* vm = wrenNewVM(&config);
    if (wrenInterpret(vm, "bench", kScript) != WREN_RESULT_SUCCESS) return 1;

    wrenEnsureSlots(vm, 1);
    wrenGetVariable(vm, "bench", "Bench", 0);
    WrenHandle* bench = wrenGetSlotHandle(vm, 0);
    const auto call = [&](const char* signature) {
        WrenHandle* method = wrenMakeCallHandle(vm, signature);
        wrenEnsureSlots(vm, 1);
        wrenSetSlotHandle(vm, 0, bench);
        const double start = now();
        if (wrenCall(vm, method) != WREN_RESULT_SUCCESS) std::exit(1);
        const double elapsed = now() - start;
        wrenReleaseHandle(vm, method);
        return elapsed;
    };

    call("setup()");
    wrenCollectGarbage(vm);
    std::printf("heap_kb %ld\n", resident_kb() - before);

    double gc = 1e30;
    for (int i = 0; i < 9; ++i) {
        const double start = now();
        wrenCollectGarbage(vm);
        gc = std::fmin(gc, now() - start);
    }
    std::printf("gc_ms %.2f\n", gc);

    for (const Section& section : kSections) {
        double best = 1e30;
        for (int i = 0; i < 7; ++i) {
            wrenCollectGarbage(vm);
            best = std::fmin(best, call(section.signature));
        }
        std::printf("%s_ms %.2f\n", section.name, best);
    }
    wrenReleaseHandle(vm, bench);
    wrenFreeVM(vm);
    return 0;
}
