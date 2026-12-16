#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <chrono>
#include <thread>
#include <vector>

#include "musa-engine/backend/assets/procedural.hpp"
#include "musa-engine/common/io/files.hpp"
#include "musa-engine/core/task/loader.hpp"
#include "musa-engine/frontend/dev/manifest.hpp"
#include "musa-engine/frontend/dev/runtime.hpp"
#include "musa-engine/common/math/mat4.hpp"
#include "musa-engine/common/math/random.hpp"
#include "musa-engine/backend/net/lobby.hpp"

namespace {

int failures = 0;

void check(bool ok, const char* what) {
    std::printf("%s %s\n", ok ? "ok  " : "FAIL", what);
    if (!ok) ++failures;
}

std::uint64_t fnv(const void* data, std::size_t size, std::uint64_t h = 0xcbf29ce484222325ULL) {
    const auto* p = static_cast<const std::uint8_t*>(data);
    for (std::size_t i = 0; i < size; ++i) h = (h ^ p[i]) * 0x100000001b3ULL;
    return h;
}

void math_tests() {
    using namespace musa::math;
    check(musa::math::sin(0.0) == 0.0 && musa::math::cos(0.0) == 1.0, "musa::math::sin(0), musa::math::cos(0)");
    double worst = 0;
    for (int i = -2000; i <= 2000; ++i) {
        const double x = i * 0.01;
        worst = std::max({worst, std::fabs(musa::math::sin(x) - std::sin(x)), std::fabs(musa::math::cos(x) - std::cos(x))});
    }
    check(worst < 1e-15, "sin/cos within 1e-15 of libm");

    std::uint64_t h = 0xcbf29ce484222325ULL;
    for (int i = 0; i < 20000; ++i) {
        const double s = musa::math::sin(i * 0.37), c = musa::math::cos(i * 0.37);
        h = fnv(&s, sizeof s, h);
        h = fnv(&c, sizeof c, h);
    }
    std::printf("     trig hash %016llx\n", static_cast<unsigned long long>(h));

    Vec3 a{1, 2, 3}, b{4, 5, 6};
    check(dot(a, b) == 32.0f, "Vec3 dot");
    check(cross(Vec3{1, 0, 0}, Vec3{0, 1, 0}) == Vec3{0, 0, 1}, "Vec3 cross");
    check(length(Vec3{3, 4, 0}) == 5.0f, "Vec3 length");
    check(dot(Vec2{3, 4}, Vec2{3, 4}) == 25.0f, "Vec2 dot ignores unused lanes");
    Mat4 m = Mat4::translation({1, 2, 3}) * Mat4::rotation_y(kPi * 0.5f);
    const Vec3 p = m.transform_point({1, 0, 0});
    check(std::fabs(p.x() - 1) < 1e-6f && std::fabs(p.y() - 2) < 1e-6f && std::fabs(p.z() - 2) < 1e-6f, "Mat4 rotation_y then translation");

    Random r1{42}, r2{42};
    bool same = true;
    for (int i = 0; i < 100; ++i) same &= r1.next() == r2.next();
    check(same, "Random is reproducible");

    std::uint64_t world = 0xcbf29ce484222325ULL;
    Vec3 pos{0, 0, 0}, vel{0.1f, 0.2f, 0.3f};
    for (int i = 0; i < 100000; ++i) {
        vel = vel + Vec3{musa::math::sin(static_cast<float>(i) * 0.01f), musa::math::cos(static_cast<float>(i) * 0.013f), 0.001f} * 0.016f;
        pos = pos + vel * 0.016f;
        if (length(vel) > 5.0f) vel = normalized(vel) * 5.0f;
    }
    world = fnv(&pos, sizeof pos, world);
    std::printf("     simulation hash %016llx\n", static_cast<unsigned long long>(world));
}

void procedural_tests() {
    using namespace musa;
    auto cube = assets::build_cube({1, 1, 1}, {1, 1, 1, 1});
    check(cube && cube->vertices.size() == 36, "cube has 36 flat vertices");
    bool outward = true;
    for (std::size_t i = 0; i + 2 < cube->indices.size(); i += 3) {
        const auto& v = cube->vertices[cube->indices[i]];
        outward &= (v.normal[0] * v.position[0] + v.normal[1] * v.position[1] + v.normal[2] * v.position[2]) > 0;
    }
    check(outward, "cube normals point outward");
    check(assets::build_grid(300, 300, 1, 1, 0, 0, {1, 1, 1, 1}, 1).has_value() == false, "grid over 65535 vertices is rejected");
    check(assets::build_grid(10, 10, 1, 1, 0.1f, 3, {1, 1, 1, 1}, 1).has_value(), "grid builds");
    check(assets::build_sphere(8, 12, 1, {1, 1, 1, 1}).has_value(), "sphere builds");
    auto texture = assets::build_checker(8, 2, {1, 1, 1, 1}, {0, 0, 0, 1}, assets::PixelFormat::Rgb565);
    check(texture.bytes.size() == 8 * 8 * 2, "RGB565 texture is 2 bytes per pixel");
}

void lobby_tests() {
    const auto rooms = musa::net::parse_lobby(R"([{"fields":{"username":"ana","core_name":"musa","player_count":2,"has_password":false,"ip":"1.2.3.4","port":55435}}])");
    check(rooms.size() == 1 && rooms[0].username == "ana" && rooms[0].players == 2 && rooms[0].port == 55435, "lobby json parses");
}

class FakeSession final : public musa::net::Session {
public:
    void update(float) override {}
    musa::net::LinkState state() const override { return musa::net::LinkState::Offline; }
    std::uint8_t player_id() const override { return 0; }
    std::uint8_t player_count() const override { return 2; }
    bool is_host() const override { return true; }
    void refresh() override {}
    musa::net::Listing listing() const override { return musa::net::Listing::Idle; }
    std::span<const musa::net::RoomInfo> rooms() const override { return {}; }
    void create_room(const std::string&, unsigned) override {}
    void join_room(std::size_t) override {}
    void leave() override {}
};

musa::InputFrame scripted_input(int frame) {
    musa::InputFrame input;
    input.pads[0].buttons = (frame / 30) % 2 ? (1u << 6) : (1u << 7);
    input.pads[0].axes[1] = static_cast<std::int16_t>((frame % 90) * 300 - 13000);
    input.pads[1].buttons = (frame / 45) % 2 ? (1u << 8) : 0;
    return input;
}

std::uint64_t run_frames(musa::game::Runtime& runtime, int from, int to) {
    for (int i = from; i < to; ++i) {
        runtime.update(scripted_input(i));
        runtime.draw();
    }
    std::vector<std::uint8_t> state(runtime.state_size());
    if (!runtime.save(state)) return 0;
    return fnv(state.data(), state.size());
}

void runtime_tests() {
    FakeSession session;
    std::vector<std::string> logs;
    const auto manifest = musa::game::load_manifest(std::string{MUSA_GAMES_DIR} + "/paper-plane/musa.toml");
    check(manifest && manifest->width == 1280 && manifest->height == 720 && manifest->script.filename() == "game.wren", "musa.toml gives the script and 1280x720");
    if (!manifest) return;
    const std::string path = manifest->script;
    auto a = musa::game::Runtime::open(manifest->root, path, session, [&](std::string_view line) { logs.emplace_back(line); }, 0);
    if (!a) {
        std::printf("FAIL open game: %s\n", a.error().c_str());
        ++failures;
        return;
    }
    auto b = musa::game::Runtime::open(manifest->root, path, session, [](std::string_view) {}, 0);
    check(b.has_value(), "game opens twice");

    const auto hash_a = run_frames(**a, 0, 600);
    const auto hash_b = run_frames(**b, 0, 600);
    check(hash_a != 0 && hash_a == hash_b, "two runs with the same inputs reach the same state");
    check(!(*a)->scene().commands.empty(), "the game draws something");
    std::printf("     state hash after 600 frames %016llx, %zu draw commands\n", static_cast<unsigned long long>(hash_a), (*a)->scene().commands.size());

    std::vector<std::uint8_t> snapshot((*a)->state_size());
    check((*a)->save(snapshot).has_value(), "state saves");
    const auto at_600 = fnv(snapshot.data(), snapshot.size());
    const auto hash_a_900 = run_frames(**a, 600, 900);

    check((*a)->load(snapshot).has_value(), "state loads");
    std::vector<std::uint8_t> reloaded((*a)->state_size());
    (void)(*a)->save(reloaded);
    check(fnv(reloaded.data(), reloaded.size()) == at_600, "save, load, save gives identical bytes");
    const auto replay_900 = run_frames(**a, 600, 900);
    check(replay_900 == hash_a_900, "rollback: rewinding to frame 600 and replaying reaches the same frame 900");

    auto c = musa::game::Runtime::open(manifest->root, path, session, [](std::string_view) {}, 0);
    check((*c)->load(snapshot).has_value(), "a second instance loads the first one's state");
    check(run_frames(**c, 600, 900) == hash_a_900, "a second instance continues identically (what netplay joins rely on)");

    for (const auto& line : logs) std::printf("     log: %s\n", line.c_str());
}

}

void loader_tests() {
    for (const unsigned workers : {0u, 1u, 3u}) {
        musa::Loader loader{workers};
        std::vector<int> order;
        for (int i = 0; i < 40; ++i) {
            if (i % 7 == 3) {
                loader.marker();
                order.push_back(-1);
                continue;
            }
            loader.submit([i, &order]() -> musa::Loader::Commit {
                std::this_thread::sleep_for(std::chrono::microseconds((i * 37) % 11 * 200));
                return [i, &order] { order.push_back(i); };
            });
        }
        loader.finish();
        std::vector<int> expected;
        for (int i = 0; i < 40; ++i) expected.push_back(i % 7 == 3 ? -1 : i);
        std::vector<int> committed;
        for (int v : order) if (v >= 0) committed.push_back(v);
        std::vector<int> wanted;
        for (int v : expected) if (v >= 0) wanted.push_back(v);
        check(committed == wanted, ("loader commits in submission order with " + std::to_string(workers) + " workers").c_str());
        check(loader.done() == 40 && loader.total() == 40, "loader counts every entry");
    }
}

int main() {
    math_tests();
    loader_tests();
    procedural_tests();
    lobby_tests();
    runtime_tests();
    std::printf(failures ? "%d FAILED\n" : "all passed\n", failures);
    return failures ? 1 : 0;
}
