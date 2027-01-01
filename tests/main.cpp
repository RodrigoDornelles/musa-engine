#include <fstream>
#include <filesystem>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <string>
#include <chrono>
#include <thread>
#include <vector>

#include <zlib.h>

#include "musa-engine/backend/audio/effects.hpp"
#include "musa-engine/frontend/dev/content.hpp"
#include "musa-engine/backend/assets/procedural.hpp"
#include "musa-engine/backend/assets/strip.hpp"
#include "musa-engine/backend/assets/text.hpp"
#include "musa-engine/backend/audio/mixer.hpp"
#include "musa-engine/backend/formats/archive/zip.hpp"
#include "musa-engine/backend/formats/audio/midicsv.hpp"
#include "musa-engine/backend/formats/models/glb.hpp"
#include "musa-engine/backend/graphics/text.hpp"
#include "musa-engine/common/input/mouse.hpp"
#include "musa-engine/common/io/files.hpp"
#include "musa-engine/common/io/source.hpp"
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

int worst_rgb565_step(const musa::assets::TextureData& a, const musa::assets::TextureData& b) {
    int worst = 0;
    for (std::size_t i = 0; i + 1 < a.bytes.size(); i += 2) {
        std::uint16_t p = 0, q = 0;
        std::memcpy(&p, &a.bytes[i], 2);
        std::memcpy(&q, &b.bytes[i], 2);
        worst = std::max({worst, std::abs((p >> 11) - (q >> 11)), std::abs(((p >> 5) & 63) - ((q >> 5) & 63)) / 2, std::abs((p & 31) - (q & 31))});
    }
    return worst;
}

void text_effect_tests() {
    using namespace musa;
    assets::Library library;
    assets::Fonts fonts;
    const auto bytes = assets::default_font_bytes();
    const auto added = fonts.add("", 48, {bytes.begin(), bytes.end()}, ".ttf");
    check(added.has_value(), "effect font loads");
    if (!added) return;
    const assets::FontId plain = *added;
    const std::vector<assets::TextLayer> layers{
        {-5, -4, {31, 0, 51, 255}}, {-5, 7, {31, 0, 51, 255}}, {5, -4, {31, 0, 51, 255}}, {5, 7, {31, 0, 51, 255}},
        {0, 4, {255, 77, 217, 255}}, {0, 2, {64, 89, 255, 128}}, {0, -2, {115, 217, 255, 255}}};
    assets::FontId styled = plain;
    for (const auto& layer : layers) styled = fonts.shadow(styled, layer).value_or(0);
    check(fonts.valid(styled) && fonts.layers(styled).size() == layers.size() && fonts.layers(plain).empty(), "shadows chain into a new font");
    check(fonts.shadow(plain, layers[0]).value_or(0) == fonts.shadow(plain, layers[0]).value_or(0), "equal shadows share a font");

    const auto canvas = [&] {
        auto texture = assets::make_texture(256, 128, assets::PixelFormat::Rgb565);
        for (int y = 0; y < 128; y += 8) texture.blend(0, y, 256, 8, static_cast<unsigned>(y * 2), 40, static_cast<unsigned>(255 - y), 255);
        return library.add(std::move(texture));
    };
    const assets::TextureId composed = canvas(), layered = canvas(), background = canvas();
    const std::string text = "AVTO!\nyg";
    const assets::TextColor ink{245, 247, 255, 230};
    const auto one_by_one = [&](int x, int y) {
        for (const auto& layer : layers) fonts.paint(library, layered, plain, text, x + layer.dx, y + layer.dy, layer.color);
        fonts.paint(library, layered, plain, text, x, y, ink);
    };
    const auto same = [&] { return worst_rgb565_step(*library.texture(composed), *library.texture(layered)); };
    const auto reset = [&] {
        library.texture(composed)->bytes = library.texture(background)->bytes;
        library.texture(layered)->bytes = library.texture(background)->bytes;
    };
    for (const auto& [x, y] : {std::pair{40, 20}, std::pair{-30, -25}, std::pair{200, 90}}) {
        reset();
        fonts.paint(library, composed, styled, text, x, y, ink);
        one_by_one(x, y);
        check(same() <= 2, "composed text matches the layered draw");
        check(library.texture(composed)->bytes != library.texture(background)->bytes, "composed text leaves ink");
    }
    check(fonts.cached_texts() == 1 && fonts.cached_bytes() > 0, "moving a styled string reuses its composition");
    for (int i = 0; i < 20; ++i) fonts.paint(library, composed, styled, std::to_string(i), 0, 0, ink);
    check(fonts.cached_texts() == assets::kTextCacheEntries, "the composition cache is bounded");
    const assets::FontId wide = fonts.shadow(plain, {2, 2, {0, 0, 0, 255}}).value_or(0);
    const std::string huge(2000, 'W');
    const std::size_t before = fonts.cached_bytes();
    reset();
    fonts.paint(library, composed, wide, huge, 0, 0, ink);
    fonts.paint(library, layered, plain, huge, 2, 2, {0, 0, 0, 255});
    fonts.paint(library, layered, plain, huge, 0, 0, ink);
    check(same() == 0 && fonts.cached_bytes() == before, "oversized text is drawn layer by layer");
}

void text_tests() {
    using namespace musa;
    const std::filesystem::path dir{MUSA_FIXTURES_DIR};
    auto bytes_of = [&](const char* name) {
        auto bytes = read_file(dir / name);
        return bytes ? *bytes : std::vector<std::uint8_t>{};
    };
    auto face_of = [&](const char* name) { return assets::FontFace::parse(bytes_of(name), std::filesystem::path{name}.extension().string()); };

    auto bdf = face_of("test.bdf");
    check(bdf.has_value(), "BDF parses");
    if (!bdf) return;
    const assets::FontMetrics reference = (*bdf)->metrics(10);
    check(reference.ascent == 8 && reference.descent == 2 && reference.scale == 1, "BDF metrics");
    check((*bdf)->metrics(25).scale == 2 && (*bdf)->metrics(4).scale == 1, "bitmap fonts only scale by whole steps");
    const auto g = (*bdf)->rasterize(reference, 'g');
    check(g.width == 5 && g.height == 7 && g.top == 5 && g.advance == 6, "BDF descender placement");

    for (const char* name : {"test.pcf", "test-lsb.pcf", "test.pcf.gz", "test.otb"}) {
        auto face = face_of(name);
        bool same = face.has_value();
        if (same) {
            const assets::FontMetrics m = (*face)->metrics(10);
            const int ascent = std::string_view{name} == "test.otb" ? 7 : reference.ascent;
            same = m.ascent == ascent && m.descent == reference.descent;
            for (std::uint32_t c : {' ', '?', 'A', 'W', 'g'}) {
                const auto a = (*bdf)->rasterize(reference, c), b = (*face)->rasterize(m, c);
                same = same && (*face)->has(m, c) && a.advance == b.advance && a.width == b.width && a.height == b.height && a.left == b.left && a.top == b.top && a.alpha == b.alpha;
            }
        } else {
            std::printf("     %s\n", face.error().c_str());
        }
        check(same, (std::string{name} + " matches the BDF glyphs").c_str());
    }

    bool survived = true;
    for (const char* name : {"test.bdf", "test.pcf", "test.otb", "test.pcf.gz"}) {
        const auto whole = bytes_of(name);
        for (std::size_t cut = 0; cut < whole.size(); cut += 7) {
            auto face = assets::FontFace::parse({whole.begin(), whole.begin() + static_cast<std::ptrdiff_t>(cut)}, std::filesystem::path{name}.extension().string());
            survived = survived && (!face || *face);
        }
    }
    check(survived, "truncated fonts are handled");

    assets::Library library;
    assets::Fonts fonts;
    const auto embedded = assets::default_font_bytes();
    const auto id = fonts.add("", 16, {embedded.begin(), embedded.end()}, ".ttf");
    check(id.has_value(), "embedded NotoSans loads");
    if (!id) return;
    check(fonts.find("", 16) == *id && fonts.find("", 17) == 0, "fonts are cached by path and size");
    const auto one = fonts.measure(*id, "Hello"), two = fonts.measure(*id, "Hello\nHi");
    check(one.width > 20 && one.height == fonts.line_height(*id) && two.height == 2 * one.height && two.width == one.width, "text measure");
    check(fonts.measure(*id, "\xc3\xa9").width == fonts.measure(*id, "?").width, "missing glyph falls back to ?");

    std::vector<assets::GlyphQuad> quads;
    fonts.layout(library, *id, "AA A", 10, 20, quads);
    check(quads.size() == 3 && quads[0].u0 == quads[1].u0 && quads[1].x > quads[0].x, "glyphs share one atlas slot");
    const auto* page = library.texture(quads.empty() ? 0 : quads[0].texture);
    check(page && page->format == assets::PixelFormat::Alpha8 && page->updates.size() == 1, "atlas records one upload per glyph");

    graphics::Scene scene;
    graphics::append_text(scene, quads, {1, 1, 1, 1});
    graphics::append_text(scene, quads, {1, 0, 0, 1});
    check(scene.commands.size() == 1 && scene.transients.size() == 1 && scene.transients[0].vertices.size() == 24, "text on the same page is one draw call");

    std::string every;
    for (char c = '!'; c <= '~'; ++c) every += c;
    for (int size = 40; size <= 128; size += 4) {
        const auto big = fonts.add("", size, {}, ".ttf");
        quads.clear();
        if (big) fonts.layout(library, *big, every, 0, 0, quads);
    }
    check(fonts.atlas().pages() > 1 && fonts.atlas().pages() <= assets::kAtlasMaxPages, "atlas spills into new pages");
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
    check(manifest && manifest->width == 1280 && manifest->height == 720 && manifest->scene_module == "scene/gameplay" && manifest->scene_class == "GameplayScene", "musa.toml gives the scene and 1280x720");
    if (!manifest) return;
    const std::string path = manifest->script;
    auto a = musa::game::Runtime::open(manifest->root, path, session, [&](std::string_view line) { logs.emplace_back(line); }, {.workers = 0, .scene_module = manifest->scene_module, .scene_class = manifest->scene_class, .capacity = manifest->capacity});
    if (!a) {
        std::printf("FAIL open game: %s\n", a.error().c_str());
        ++failures;
        return;
    }
    auto b = musa::game::Runtime::open(manifest->root, path, session, [](std::string_view) {}, {.workers = 0, .scene_module = manifest->scene_module, .scene_class = manifest->scene_class, .capacity = manifest->capacity});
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

    auto c = musa::game::Runtime::open(manifest->root, path, session, [](std::string_view) {}, {.workers = 0, .scene_module = manifest->scene_module, .scene_class = manifest->scene_class, .capacity = manifest->capacity});
    check((*c)->load(snapshot).has_value(), "a second instance loads the first one's state");
    check(run_frames(**c, 600, 900) == hash_a_900, "a second instance continues identically (what netplay joins rely on)");

    for (const auto& line : logs) std::printf("     log: %s\n", line.c_str());
}

void write_file(const std::filesystem::path& path, const std::string& text) {
    std::filesystem::create_directories(path.parent_path());
    std::ofstream out{path, std::ios::binary};
    out << text;
}

bool has_log(const std::vector<std::string>& logs, const std::string& text) {
    for (const auto& line : logs) if (line.find(text) != std::string::npos) return true;
    return false;
}

void scene_tests() {
    const std::filesystem::path dir = std::filesystem::temp_directory_path() / "musa_scene_tests";
    std::filesystem::remove_all(dir);

    write_file(dir / "a" / "musa.toml", "[musa.options]\nscene=\"x/y.wren:Cls\"\n");
    auto scene = musa::game::load_manifest(dir / "a" / "musa.toml");
    check(scene && scene->scene_module == "x/y" && scene->scene_class == "Cls" && scene->script == dir / "a" / "x" / "y.wren", "manifest scene= gives module and class");
    write_file(dir / "b" / "musa.toml", "[musa.options]\ngame=\"source/game.wren\"\n");
    auto legacy = musa::game::load_manifest(dir / "b" / "musa.toml");
    check(legacy && legacy->scene_module.empty() && legacy->script.filename() == "game.wren", "manifest game= still works");
    write_file(dir / "c" / "musa.toml", "[musa.options]\ngame=\"g.wren\"\nscene=\"s/m.wren:M\"\n");
    auto both = musa::game::load_manifest(dir / "c" / "musa.toml");
    check(both && both->scene_class == "M" && both->script.filename() == "m.wren", "scene wins over game");
    write_file(dir / "d" / "musa.toml", "[musa.options]\nname=\"x\"\n");
    check(!musa::game::load_manifest(dir / "d" / "musa.toml"), "manifest without scene or game fails");

    write_file(dir / "g" / "musa.toml", "[musa.options]\nscene=\"scene/main.wren:Main\"\n");
    write_file(dir / "g" / "entity" / "a.wren", "class A {\n  static value { 42 }\n}\n");
    write_file(dir / "g" / "scene" / "main.wren",
        "import \"entity/a\" for A\n"
        "class Main is Scene {\n"
        "  construct new() { _loaded = false }\n"
        "  setup() { _loaded = true }\n"
        "  world() {\n"
        "    var w = World.new()\n"
        "    w.gravity = Vec3.new(0, -3.5, 0)\n"
        "    return w\n"
        "  }\n"
        "  update(dt) {\n"
        "    if (Game.time < 0.02) System.print(\"value=%(A.value) loaded=%(_loaded) gravity=%(World.gravity.y)\")\n"
        "  }\n"
        "}\n");
    FakeSession session;
    std::vector<std::string> logs;
    auto manifest = musa::game::load_manifest(dir / "g" / "musa.toml");
    if (!manifest) return;
    auto runtime = musa::game::Runtime::open(manifest->root, manifest->script, session, [&](std::string_view line) { logs.emplace_back(line); }, {.workers = 0, .scene_module = manifest->scene_module, .scene_class = manifest->scene_class, .capacity = manifest->capacity});
    check(runtime.has_value(), "scene game with absolute imports opens");
    if (!runtime) {
        std::printf("     %s\n", runtime.error().c_str());
        return;
    }
    run_frames(**runtime, 0, 5);
    check(has_log(logs, "value=42"), "absolute import entity/a resolves from the game root");
    check(has_log(logs, "loaded=true"), "Scene.setup() runs before the first update");
    check(has_log(logs, "gravity=-3.5"), "World.gravity follows world()");
    check(!(*runtime)->faulted(), "scene game does not fault");

    write_file(dir / "bad" / "musa.toml", "[musa.options]\nscene=\"scene/main.wren:Main\"\n");
    write_file(dir / "bad" / "scene" / "main.wren", "import \"../x\" for X\nclass Main is Scene {}\n");
    auto bad_manifest = musa::game::load_manifest(dir / "bad" / "musa.toml");
    auto bad = musa::game::Runtime::open(bad_manifest->root, bad_manifest->script, session, [](std::string_view) {}, {.workers = 0, .scene_module = bad_manifest->scene_module, .scene_class = bad_manifest->scene_class, .capacity = bad_manifest->capacity});
    check(!bad, "imports with .. are rejected");

    const auto ship = musa::game::load_manifest(std::string{MUSA_GAMES_DIR} + "/spaceshipper/musa.toml");
    check(ship.has_value(), "spaceshipper manifest loads");
    if (ship) {
        std::vector<std::string> ship_logs;
        auto game = musa::game::Runtime::open(ship->root, ship->script, session, [&](std::string_view line) { ship_logs.emplace_back(line); }, {.workers = 0, .scene_module = ship->scene_module, .scene_class = ship->scene_class, .capacity = ship->capacity});
        check(game.has_value(), "spaceshipper opens");
        if (game) {
            run_frames(**game, 0, 60);
            check(!(*game)->faulted(), "spaceshipper runs 60 frames");
        }
    }

    write_file(dir / "s" / "musa.toml", "[musa.options]\nscene=\"scene/main.wren:Main\"\n");
    write_file(dir / "s" / "first" / "a.wren",
        "class A {\n"
        "  static setup() {\n    __x = 11\n    Engine.log(\"setup A\")\n  }\n"
        "  construct new() { _v = __x }\n"
        "  v { _v }\n"
        "}\n");
    write_file(dir / "s" / "second" / "b.wren",
        "import \"first/a\" for A\n"
        "class Plain {\n  static value { 1 }\n}\n"
        "class B is Object {\n"
        "  static   setup( ) {\n    __x = 22\n    Engine.log(\"setup B\")\n  }\n"
        "  construct new() { _v = __x }\n"
        "  v { _v }\n"
        "}\n"
        "var text = \"class Fake { static setup() { } }\"\n"
        "// class Ghost { static setup() {} }\n");
    write_file(dir / "s" / "scene" / "main.wren",
        "import \"second/b\" for B\n"
        "import \"first/a\" for A\n"
        "class Main is Scene {\n"
        "  construct new() {}\n"
        "  update(dt) {\n"
        "    if (Game.time < 0.02) Engine.log(\"values=%(A.new().v),%(B.new().v)\")\n"
        "  }\n"
        "}\n");
    auto sm = musa::game::load_manifest(dir / "s" / "musa.toml");
    std::vector<std::string> slogs;
    auto sr = musa::game::Runtime::open(sm->root, sm->script, session, [&](std::string_view line) { slogs.emplace_back(line); }, {.workers = 0, .scene_module = sm->scene_module, .scene_class = sm->scene_class, .capacity = sm->capacity});
    check(sr.has_value(), "auto setup game opens");
    if (!sr) std::printf("     %s\n", sr.error().c_str());
    if (sr) {
        run_frames(**sr, 0, 5);
        check(has_log(slogs, "values=11,22"), "static setup() filled class fields before first use");
        std::size_t ia = 0, ib = 0, na = 0, nb = 0;
        for (std::size_t k = 0; k < slogs.size(); ++k) {
            if (slogs[k].find("setup A") != std::string::npos) { ia = k; ++na; }
            if (slogs[k].find("setup B") != std::string::npos) { ib = k; ++nb; }
        }
        check(na == 1 && nb == 1, "static setup() runs once per VM even if imported twice");
        check(ia < ib, "setup of an imported module runs before its importer");
        check(!has_log(slogs, "Fake") && !has_log(slogs, "Ghost") && !has_log(slogs, "Plain"), "classes without setup and strings or comments are ignored");
        check(!(*sr)->faulted(), "auto setup game does not fault");
    }

    write_file(dir / "e" / "musa.toml", "[musa.options]\nscene=\"scene/main.wren:Main\"\n");
    write_file(dir / "e" / "m" / "boom.wren", "class Boom {\n  static setup() { Fiber.abort(\"kaput\") }\n}\n");
    write_file(dir / "e" / "scene" / "main.wren", "import \"m/boom\" for Boom\nclass Main is Scene {\n  construct new() {}\n}\n");
    auto em = musa::game::load_manifest(dir / "e" / "musa.toml");
    auto er = musa::game::Runtime::open(em->root, em->script, session, [](std::string_view) {}, {.workers = 0, .scene_module = em->scene_module, .scene_class = em->scene_class, .capacity = em->capacity});
    check(!er && er.error().find("m/boom.Boom.setup()") != std::string::npos, "setup error names Module.Class.setup()");

    auto broken = musa::game::Runtime::open(em->root, em->script, session, [](std::string_view) {}, {.workers = 0, .scene_module = em->scene_module, .scene_class = em->scene_class, .capacity = em->capacity, .development = true});
    check(broken.has_value() && (*broken)->faulted(), "development opens a broken game stopped");
    if (broken) {
        (*broken)->update({});
        (*broken)->draw();
        check(!(*broken)->scene().commands.empty(), "development draws the error on screen");
    }
    write_file(dir / "env" / "musa.toml", "[musa.options]\nscene=\"s/m.wren:M\"\n[core.options]\nmusa-environment=\"development\"\n");
    auto env = musa::game::load_manifest(dir / "env" / "musa.toml");
    check(env && env->development && !em->development, "musa-environment selects development");

    write_file(dir / "musa_class" / "musa.toml", "[musa.options]\nscene=\"scene/main.wren:Main\"\n[memory]\narena-wren=\"8MB\"\n");
    write_file(dir / "musa_class" / "scene" / "main.wren", "class Main is Scene {\n  construct new() {}\n  setup() {\n    Engine.log(\"device=%(Musa.deviceName)\")\n    Engine.log(\"memory=%(Musa.usedVmMemory > 0 && Musa.freeVmMemory > 0 && Musa.usedVmMemory + Musa.freeVmMemory <= Musa.totalVmMemory + 1024)\")\n  }\n}\n");
    {
        auto mm = musa::game::load_manifest(dir / "musa_class" / "musa.toml");
        check(mm && mm->wren_memory == 8u * 1024 * 1024, "memory arena-wren reads megabytes");
        write_file(dir / "big" / "musa.toml", "[musa.options]\nscene=\"scene/main.wren:Main\"\n[memory]\narena-wren=\"33MB\"\n");
        const auto big = musa::game::load_manifest(dir / "big" / "musa.toml");
        check(!big && big.error().find("between 1MB and 32MB") != std::string::npos, "memory arena-wren above 32MB fails");
        std::vector<std::string> out;
        auto mr = musa::game::Runtime::open(mm->root, mm->script, session, [&](std::string_view line) { out.emplace_back(line); }, {.workers = 0, .scene_module = mm->scene_module, .scene_class = mm->scene_class, .device = "retroarch", .wren_memory = mm->wren_memory});
        check(mr.has_value() && has_log(out, "device=retroarch"), "Musa.deviceName names the host");
        check(has_log(out, "memory=true"), "Musa reports the vm memory");
    }

    write_file(dir / "skip" / "musa.toml", "[musa.options]\nscene=\"scene/main.wren:Main\"\n");
    write_file(dir / "skip" / "scene" / "main.wren", "class Main is Scene {\n  construct new() {}\n  setup() {\n    Engine.log(\"before=%(Musa.coreOption[\"musa-frameskip\"])\")\n    Musa.coreOption[\"musa-frameskip\"] = 1\n    Engine.log(\"after=%(Musa.coreOption[\"musa-frameskip\"])\")\n  }\n}\n");
    {
        auto sm = musa::game::load_manifest(dir / "skip" / "musa.toml");
        std::vector<std::string> out;
        auto sr = musa::game::Runtime::open(sm->root, sm->script, session, [&](std::string_view line) { out.emplace_back(line); }, {.workers = 0, .scene_module = sm->scene_module, .scene_class = sm->scene_class});
        check(sr.has_value() && !has_log(out, "before=1") && has_log(out, "after=1") && (*sr)->frameskip() == 1u, "Musa.coreOption sets the frameskip");
    }

    auto order_of = [&](const std::string& name, const std::vector<std::pair<std::string, std::string>>& files, const std::string& main_body) {
        const std::filesystem::path root = dir / name;
        write_file(root / "musa.toml", "[musa.options]\nscene=\"scene/main.wren:Main\"\n");
        for (const auto& [file, text] : files) write_file(root / file, text);
        write_file(root / "scene" / "main.wren", main_body + "class Main is Scene {\n  construct new() {}\n}\n");
        auto m = musa::game::load_manifest(root / "musa.toml");
        std::string joined;
        std::vector<std::string> out;
        auto r = musa::game::Runtime::open(m->root, m->script, session, [&](std::string_view line) { out.emplace_back(line); }, {.workers = 0, .scene_module = m->scene_module, .scene_class = m->scene_class, .capacity = m->capacity});
        if (!r) return std::string{"ERR "} + r.error();
        for (const auto& line : out) if (line.rfind("S:", 0) == 0) joined += line.substr(2);
        return joined;
    };
    auto setup_class = [](const std::string& cls, const std::string& imports, const std::string& body) {
        return imports + "class " + cls + " {\n  static setup() {\n    " + body + "\n    Engine.log(\"S:" + cls + "\")\n  }\n}\n";
    };
    check(order_of("o1", {{"a.wren", setup_class("A", "import \"b\" for B\n", "")}, {"b.wren", setup_class("B", "", "")}}, "import \"a\" for A\n") == "BA", "importee setup runs before importer");
    check(order_of("o2", {{"a.wren", setup_class("A", "import \"b\" for B\n", "")}, {"b.wren", setup_class("B", "import \"c\" for C\n", "")}, {"c.wren", setup_class("C", "", "")}}, "import \"a\" for A\n") == "CBA", "chain setup order is C B A");
    check(order_of("o3", {{"x.wren", setup_class("X", "", "")}, {"y.wren", setup_class("Y", "", "")}}, "import \"x\" for X\nimport \"y\" for Y\n") == "XY", "sibling imports keep import order");
    check(order_of("o4", {{"a.wren", "import \"b\" for B\nclass A {\n  static setup() {\n    Engine.log(\"S:\" + B.mesh)\n  }\n}\n"}, {"b.wren", "class B {\n  static mesh { __mesh }\n  static setup() { __mesh = \"ready\" }\n}\n"}}, "import \"a\" for A\n") == "ready", "setup of importer reads field filled by importee setup");
    write_file(dir / "ds" / ".hidden" / "x.wren", "");
    write_file(dir / "ds" / ".dot.wren", "");
    write_file(dir / "ds" / "b.wren", "");
    write_file(dir / "ds" / "a" / "z.wren", "");
    write_file(dir / "ds" / "a" / "c.txt", "");
    write_file(dir / "ds" / "a" / "b.wren", "");
    const auto listed = musa::DirSource{dir / "ds"}.list({}, ".wren");
    check(listed.size() == 3 && listed[0] == "a/b.wren" && listed[1] == "a/z.wren" && listed[2] == "b.wren", "DirSource::list is sorted and skips hidden entries");
    auto text = musa::DirSource{dir / "ds"}.read_text("b.wren");
    check(text && text->empty(), "DirSource::read_text reads relative files");

    auto make_game = [&](const std::string& name, const std::string& scene_body, const std::string& imports) {
        const std::filesystem::path root = dir / name;
        write_file(root / "musa.toml", "[musa.options]\nscene=\"scene/main.wren:Main\"\n");
        write_file(root / "scene" / "main.wren", imports + scene_body);
        return musa::game::load_manifest(root / "musa.toml");
    };
    const std::string good_scene = "class Main is Scene {\n  construct new() {}\n}\n";
    auto open_game = [&](const musa::Result<musa::game::Manifest>& m, std::vector<std::string>& out, bool discover) {
        return musa::game::Runtime::open(m->root, m->script, session, [&](std::string_view line) { out.emplace_back(line); }, {.workers = 0, .scene_module = m->scene_module, .scene_class = m->scene_class, .discover = discover, .capacity = m->capacity});
    };

    auto dm = make_game("dis", good_scene, "import \"lib/used\" for Used\n");
    write_file(dir / "dis" / "lib" / "used.wren", "class Used {}\n");
    write_file(dir / "dis" / "lib" / "loose.wren", "class Loose {}\n");
    std::vector<std::string> dlogs;
    auto dr = open_game(dm, dlogs, true);
    check(dr.has_value(), "discover game opens");
    check(has_log(dlogs, "warning: lib/loose.wren is never imported"), "discover warns about an unimported file");
    check(!has_log(dlogs, "lib/used.wren") && !has_log(dlogs, "scene/main.wren"), "discover does not warn about imported files or the scene");
    std::vector<std::string> nlogs;
    auto nr = open_game(dm, nlogs, false);
    check(nr.has_value() && !has_log(nlogs, "never imported"), "discover=false lists nothing");

    if (dr) {
        check(!(*dr)->script_changed(), "discover game starts unchanged");
        write_file(dir / "dis" / "lib" / "fresh.wren", "class Fresh {}\n");
        std::filesystem::last_write_time(dir / "dis" / "lib" / "fresh.wren", std::filesystem::file_time_type::clock::now() + std::chrono::seconds(5));
        check((*dr)->script_changed(), "hot reload sees a new file when discover is on");
    }
    if (nr) check(!(*nr)->script_changed(), "hot reload ignores new files when discover is off");

    auto bm = make_game("notscene", "class Main {\n  construct new() {}\n}\n", "");
    std::vector<std::string> blogs;
    auto br = open_game(bm, blogs, false);
    check(!br && br.error().find("Main must extend Scene") != std::string::npos, "entry class that is not a Scene is rejected");
    if (!br) std::printf("     %s\n", br.error().c_str());

    auto cm = make_game("noctor", "class Main is Scene {}\n", "");
    auto cr = open_game(cm, blogs, false);
    check(!cr && cr.error().find("Main needs construct new()") != std::string::npos, "scene without construct gives a clear error");
    if (!cr) std::printf("     %s\n", cr.error().c_str());

    auto mm = make_game("noclass", "class Other is Scene {\n  construct new() {}\n}\n", "");
    auto mr = open_game(mm, blogs, false);
    check(!mr && mr.error().find("Main") != std::string::npos && mr.error().find("scene/main") != std::string::npos, "missing scene class names module and class");
    if (!mr) std::printf("     %s\n", mr.error().c_str());


    auto cap_game = [&](const std::string& name, const std::string& toml_extra, const std::string& script_extra, const std::string& body) {
        const std::filesystem::path root = dir / name;
        write_file(root / "musa.toml", "[musa.options]\nscene=\"scene/main.wren:Main\"\n" + toml_extra);
        write_file(root / "scene" / "main.wren", script_extra + "class Main is Scene {\n  construct new() {}\n" + body + "}\n");
        return musa::game::load_manifest(root / "musa.toml");
    };
    auto cap_open = [&](const musa::Result<musa::game::Manifest>& m) {
        return musa::game::Runtime::open(m->root, m->script, session, [](std::string_view) {}, {.workers = 0, .scene_module = m->scene_module, .scene_class = m->scene_class, .capacity = m->capacity});
    };
    auto c4 = cap_game("cap4", "[memory]\nstate-size=4096\n", "", "");
    auto c64 = cap_game("cap64", "[memory]\nstate-size=\"64KB\"\n", "", "");
    auto c64u = cap_game("cap64u", "[memory]\nstate-size=64K\n", "", "");
    check(c4 && c4->capacity == 4096 && c64 && c64->capacity == 65536 && c64u && c64u->capacity == 65536, "manifest reads capacity in bytes and with k suffix");
    for (const char* bad : {"abc", "0", "-5", "k", "12x"}) {
        auto bm2 = cap_game("capbad", std::string{"[memory]\nstate-size="} + bad + "\n", "", "");
        check(!bm2 && bm2.error().find("musa.toml: memory state-size must be a positive size") != std::string::npos, "invalid capacity is rejected with a clear error");
    }
    auto base = cap_game("capnone", "", "", "");
    auto base_run = cap_open(base);
    auto toml_run = cap_open(c4);
    auto legacy_run = cap_open(cap_game("caplegacy", "", "Game.capacity = 128\n", ""));
    check(base && base->capacity == 0 && base_run && toml_run, "capacity games open");
    check(!legacy_run, "script Game.capacity= no longer exists");
    const auto moved = cap_game("capmoved", "capacity=64\n", "", "");
    check(!moved && moved.error().find("[memory] state-size") != std::string::npos, "old capacity key points to state-size");
    if (base_run && toml_run) {
        const std::size_t fixed = (*base_run)->state_size() - 16384;
        check(fixed + 4096 == (*toml_run)->state_size(), "toml capacity sets the state size");
    }
    auto big = cap_open(cap_game("capbig", "[memory]\nstate-size=64\n", "", "  save() { \"0123456789012345678901234567890123456789012345678901234567890123456789\" }\n"));
    check(big.has_value(), "small capacity game opens");
    if (big) {
        std::vector<std::uint8_t> out((*big)->state_size());
        auto saved = (*big)->save(out);
        check(!saved && saved.error().find("state-size is 64") != std::string::npos && saved.error().find("state needs") != std::string::npos, "state larger than capacity fails with a clear message");
        if (!saved) std::printf("     %s\n", saved.error().c_str());
    }
    const auto paper = musa::game::load_manifest(std::string{MUSA_GAMES_DIR} + "/paper-plane/musa.toml");
    check(paper && paper->capacity == 1024 && ship && ship->capacity == 65536, "real games declare capacity in musa.toml");
    if (paper && ship && base_run) {
        const std::size_t fixed = (*base_run)->state_size() - 16384;
        auto pr = cap_open(paper);
        auto sr2 = cap_open(ship);
        check(pr && sr2 && (*pr)->state_size() == fixed + 1024 && (*sr2)->state_size() == fixed + 65536, "real games open with the capacity from musa.toml");
    }

    std::filesystem::remove_all(dir);
}

void mouse_tests() {
    musa::MouseTracker tracker;
    auto state = tracker.apply({}, 640, 480);
    check(state.x == 320 && state.y == 240 && !state.moved, "mouse starts centred and still");
    state = tracker.apply({.delta_x = 10, .delta_y = -20}, 640, 480);
    check(state.x == 330 && state.y == 220 && state.moved, "relative mouse moves the cursor");
    state = tracker.apply({.pointer_x = -0x7fff, .pointer_y = 0x7fff}, 640, 480);
    check(state.x == 0 && state.y == 479, "pointer maps to screen pixels");
    state = tracker.apply({.delta_x = 50, .pointer_x = -0x7fff, .pointer_y = 0x7fff}, 640, 480);
    check(state.x == 0 && !state.moved, "deltas are ignored while the pointer sits on an edge");
    state = tracker.apply({.pointer_x = -0x8000, .pointer_y = -0x8000}, 640, 480);
    check(state.x == 0 && state.y == 479, "offscreen pointer keeps the cursor");
    state = tracker.apply({.pointer_x = 0, .pointer_y = 0, .touch = true, .wheel_up = true}, 640, 480);
    check(state.x == 320 && state.y == 240 && state.held(0) && !state.held(1) && state.wheel == 1, "touch is the left button");
}

void i18n_tests() {
    const auto catalog = musa::parse_po("\xEF\xBB\xBFmsgid \"\"\nmsgstr \"\"\n\"Language-Name: Portugu\xc3\xaas\\n\"\n\nmsgid \"Play\"\nmsgstr \"Jogar\"\nmsgid \"Two \"\n\"lines\"\nmsgstr \"Duas\\nlinhas\"\n\n#, fuzzy\nmsgid \"Draft\"\nmsgstr \"Rascunho\"\n\nmsgid \"Empty\"\nmsgstr \"\"\n\nmsgctxt \"menu\"\nmsgid \"Back\"\nmsgstr \"Voltar\"\n\nmsgid \"pin\"\nmsgid_plural \"pins\"\nmsgstr[0] \"pino\"\nmsgstr[1] \"pinos\"\n");
    check(catalog.name == "Portugu\xc3\xaas" && catalog.entries.size() == 2 && catalog.entries.at("Two lines") == "Duas\nlinhas", "po parser keeps only finished plain entries");

    const std::filesystem::path dir = std::filesystem::temp_directory_path() / "musa_i18n_tests";
    std::filesystem::remove_all(dir);
    write_file(dir / "musa.toml", "[musa.options]\nscene=\"scene/main.wren:Main\"\n");
    write_file(dir / "i18n" / "pt_BR.po", "msgid \"Play\"\nmsgstr \"Jogar\"\n\nmsgid \"{0} wins by {1}\"\nmsgstr \"{0} vence por {1}\"\n");
    write_file(dir / "i18n" / "es.po", "msgid \"\"\nmsgstr \"Language-Name: Espanol\\n\"\n\nmsgid \"Play\"\nmsgstr \"Jugar\"\n");
    write_file(dir / "scene" / "main.wren",
        "class Main is Scene {\n"
        "  construct new() { super() }\n"
        "  setup() { Engine.log(\"count=%(I18n.load(\"i18n\"))\") }\n"
        "  update(dt) {\n"
        "    var p = 0\n"
        "    if (Input.mousePressed(MouseButton.left)) p = 1\n"
        "    if (Input.mouseReleased(MouseButton.left)) p = 2\n"
        "    Engine.log(\"mouse=%(Input.mouseX),%(Input.mouse.y) %(p) %(Input.mouseMoved) %(Input.mouseWheel) over=%(Input.mouseOver(0, 0, 11, 21))\")\n"
        "    Engine.log(\"text=%(I18n.language)|%(I18n.t(\"Play\"))|%(I18n.t(\"Nope\"))|%(I18n.t(\"{0} wins by {1}\", [\"Ana\", 7]))\")\n"
        "    if (Input.pressed(0, Button.a)) I18n.language = \"es_ES\"\n"
        "    if (Input.pressed(0, Button.b)) I18n.language = null\n"
        "    if (Input.pressed(0, Button.x)) Engine.log(\"list=%(I18n.languages) %(I18n.name(\"es\")) sys=%(I18n.systemLanguage)\")\n"
        "  }\n"
        "}\n");
    FakeSession session;
    std::vector<std::string> logs;
    auto manifest = musa::game::load_manifest(dir / "musa.toml");
    auto runtime = musa::game::Runtime::open(manifest->root, manifest->script, session, [&](std::string_view line) { logs.emplace_back(line); }, {.workers = 0, .scene_module = manifest->scene_module, .scene_class = manifest->scene_class, .language = "pt-PT"});
    check(runtime.has_value(), "i18n game opens");
    if (!runtime) {
        std::printf("     %s\n", runtime.error().c_str());
        return;
    }
    const auto step = [&](std::uint16_t pad, musa::MouseState mouse) {
        logs.clear();
        musa::InputFrame input;
        input.pads[0].buttons = pad;
        input.mouse = mouse;
        (*runtime)->update(input);
    };
    step(0, {.x = 10, .y = 20, .wheel = -1, .buttons = 1, .moved = true});
    check(has_log(logs, "mouse=10,20 1 true -1 over=true"), "script reads the mouse and the press edge");
    check(has_log(logs, "text=pt-BR|Jogar|Nope|Ana vence por 7"), "regional fallback, msgid fallback and placeholders");
    std::vector<std::uint8_t> state((*runtime)->state_size());
    check((*runtime)->save(state).has_value(), "mouse state saves");
    step(0, {.x = 11, .y = 20});
    check(has_log(logs, "mouse=11,20 2 false 0 over=false"), "release edge");
    check((*runtime)->load(state).has_value(), "mouse state loads");
    step(0, {.x = 10, .y = 20, .buttons = 1});
    check(has_log(logs, "mouse=10,20 0 "), "loaded state remembers the held button");
    step(1u << 8, {});
    step(0, {});
    check(has_log(logs, "text=es|Jugar|Nope|Ana wins by 7"), "the game forces a language");
    step(1u << 9, {});
    check(has_log(logs, "list=[es, pt-BR] Espanol sys=pt-PT"), "languages are listed");
    check((*runtime)->restart().has_value(), "i18n game restarts");
    step(0, {});
    check(has_log(logs, "text=es|Jugar"), "forced language survives a restart");
    step(1u << 0, {});
    step(0, {});
    check(has_log(logs, "text=pt-BR|Jogar"), "null goes back to the system language");
    std::filesystem::remove_all(dir);
}

}

std::string bowling_script() {
    return R"WREN(
class Main is Scene {
  construct new() {
    super()
  }
  setup() {
    _world = Physics.new({"gravity": [0, -9.81, 0], "fixedStep": 1 / 120, "iterations": 20})
    _world.clear = Vec4.new(0, 0, 0, 1)
    _lane = _world.body({"type": "static", "shape": "box", "size": [2, 0.2, 24], "position": [0, -0.1, 10], "friction": 0.2})
    _pins = []
    for (row in 0...4) {
      for (i in 0..row) {
        _pins.add(_world.body({"shape": "cylinder", "radius": 0.0605, "height": 0.381, "mass": 1.53,
          "position": [(i - row / 2) * 0.3048, 0.1906, 18.288 + row * 0.264], "friction": 0.4, "restitution": 0.3}))
      }
    }
    _ball = _world.body({"shape": "sphere", "radius": 0.109, "mass": 6.35, "position": [0, 0.109, 12], "friction": 0.2})
    _hits = 0
    _own = 0
    _frame = 0
    _world.on("collision") {|a, b, contact|
      _hits = _hits + 1
      if (contact.depth < 0 || contact.normal.length < 0.9 || contact.speed < 0) Fiber.abort("bad contact")
    }
    _ball.on("collision") {|other, contact| _own = _own + 1 }
    var points = [Vec3.new(0, 0, 0), Vec3.new(1, 0, 0), Vec3.new(0, 0, 1)]
    var up = [Vec3.up, Vec3.up, Vec3.up]
    _model = Model.mesh(points, [0, 1, 2], [Vec4.white, Vec4.white, Vec4.white], up, [Vec2.new(0, 0), Vec2.new(1, 0), Vec2.new(0, 1)])
    _model.texture = Texture.pixels(4, 1, [Vec4.white, Vec4.white, Vec4.white, Vec4.white])
    _model.matcap = Texture.pixels(2, 2, [Vec4.white, Vec4.white, Vec4.white, Vec4.white])
    _model.specular = 0.5
    _canvas = Canvas.new(256, 64)
    if (_canvas.width != 256 || _canvas.height != 64) Fiber.abort("canvas size")
    Model.mesh(points, [0, 1, 2], Vec4.white, up)
    Model.mesh(points, [0, 1, 2], Vec4.white)
    if (Screen.quality != "high") Fiber.abort("quality should start high")
    Screen.quality = "low"
    Screen.quality = "high"
    Camera.position = Vec3.new(0, 1.5, 9)
    Camera.lookAt(Vec3.new(0, 0, 18))
  }
  world() { _world }
  update(dt) {
    _frame = _frame + 1
    if (_frame == 90) {
      var down = _pins.where {|p| p.up.y < 0.7 }.count
      if (down != 0) Fiber.abort("pins fell before the ball was thrown: %(down)")
      if (!_pins.all {|p| p.sleeping }) Fiber.abort("standing pins never fell asleep")
      _ball.setVelocity([0.3, 0, 7])
    }
    if (_frame == 600) {
      var down = _pins.where {|p| p.up.y < 0.7 }.count
      Engine.log("bowling down=%(down) hits=%(_hits) own=%(_own) settled=%(_world.settled) ball=%(_ball.position)")
    }
  }
  draw() {
    for (pin in _pins) {
      Draw.reflection(_model, pin.position, pin.rotation, Vec3.one)
      Draw.model(_model, pin.position, pin.rotation, Vec3.one)
    }
    Draw.blend(_model, _lane.position, _lane.rotation, Vec3.one)
    Draw.rect(10, 10, 100, 8, Vec4.new(1, 0, 0, 0.5))
    Draw.shadow(_ball.position, 0.1, 0.5, 0.004)
    Draw.contact(_ball.position, 0.1, 0.7)
    Draw.contact(_ball.position, 0.1, 0.7, 0)
    _canvas.clear(Vec4.new(0, 0, 0, 1))
    _canvas.rect(-4, -4, 1000, 8, Vec4.new(1, 0, 1, 0.5))
    _canvas.text(Font.default(16), "STRIKE!\n%(_frame)", 4, 4, Vec4.white)
    _canvas.text(Font.default(32), "X", 250, 60, Vec4.white)
    _model.texture = _canvas.texture
  }
  save() { [_hits, _own, _frame, _ball.id, _pins.map {|p| p.id }.toList] }
  load(state) {
    _hits = state[0]
    _own = state[1]
    _frame = state[2]
    _ball = _world.find(state[3])
    _pins = state[4].map {|id| _world.find(id) }.toList
  }
}
)WREN";
}

std::string physics_script() {
    return R"WREN(
class Main is Scene {
  construct new() {
    super()
  }
  setup() {
    var w = Physics.new({"dimension": 2, "gravity": [0, -9.81]})
    w.body({"type": "static", "shape": "box", "size": [20, 1], "position": [0, -1], "friction": 0.8})
    var box = w.body({"type": "dynamic", "shape": "box", "size": [1, 1], "position": [0, 5], "mass": 1, "friction": 0.5,
      "restitution": 0.2, "linearDamping": 0.01, "angularDamping": 0.05})
    var ball = w.body({"type": "dynamic", "shape": "sphere", "radius": 0.5, "position": [2, 5], "mass": 1})
    box.setRotation(0)
    box.setVelocity([0, 0])
    box.applyForce([0, 100])
    box.applyImpulse([0, 5])
    box.sleep()
    box.wake()
    box.category = 2
    box.mask = 1 | 4
    var hits = 0
    w.on("collision") {|a, b, contact| hits = hits + 1 }
    for (i in 0...180) w.update(1 / 60)
    Engine.log("2d box=%(box.position.y > -0.1 && box.position.y < 0.1) ball=%(ball.position.y > -0.1 && ball.position.y < 0.1) type=%(box.position.type) rot=%(box.rotation.type) mass=%(box.mass) hits=%(hits > 1)")
    box.destroy()
    ball.destroy()
    w.destroy()
    Engine.log("2d destroyed=%(!w.alive) gravity=%(World.gravity.y < -9)")

    _world = Physics.new()
    var post = _world.body({"type": "static", "size": [0.2, 0.2, 0.2], "position": [0, 5, 0]})
    var arm = _world.body({"size": [1, 0.1, 0.1], "position": [0.7, 5, 0]})
    _hinge = _world.joint("hinge", {"bodyA": arm, "bodyB": post, "anchor": [0, 5, 0], "axis": [0, 0, 1]})
    _hinge.setLimits(-45, 45)
    var kinds = ["ball", "slider", "fixed", "universal", "hinge2"]
    for (i in 0...kinds.count) {
      var a = _world.body({"position": [3 + i * 3, 3, 0]})
      var b = _world.body({"position": [3 + i * 3, 4.5, 0]})
      var j = _world.joint(kinds[i], {"bodyA": a, "bodyB": b, "anchor": [3 + i * 3, 3.75, 0], "axis": [0, 1, 0], "axis2": [1, 0, 0]})
      if (kinds[i] == "slider" || kinds[i] == "universal" || kinds[i] == "hinge2") j.setMotor(1, 1)
    }
    _world.body({"type": "static", "size": [60, 1, 10], "position": [8, -0.5, 0]})
    var capsule = _world.body({"shape": "capsule", "radius": 0.2, "height": 0.4, "position": [-5, 2, 0], "rotation": [0.3, 0.4, 0.5]})
    var r = capsule.rotation
    Engine.log("euler=%((r - Vec3.new(0.3, 0.4, 0.5)).length < 0.0001)")
    _arm = arm
    _frame = 0
  }
  world() { _world }
  update(dt) {
    _frame = _frame + 1
    if (_frame == 120) Engine.log("hinge=%(_hinge.angle.abs > 40 && _hinge.angle.abs < 50) armRot=%(_arm.rotation.z.abs > 0.6)")
  }
  save() { [_frame] }
  load(state) { _frame = state[0] }
}
)WREN";
}

void physics_tests() {
    const std::filesystem::path dir = std::filesystem::temp_directory_path() / "musa_physics_tests";
    std::filesystem::remove_all(dir);
    FakeSession session;
    const std::string toml = "[musa.options]\nscene=\"scene/main.wren:Main\"\n[memory]\nstate-size=\"64k\"\n";
    for (const auto& [name, script] : {std::pair{std::string{"bowling"}, bowling_script()}, std::pair{std::string{"mixed"}, physics_script()}}) {
        write_file(dir / name / "musa.toml", toml);
        write_file(dir / name / "scene" / "main.wren", script);
        const auto manifest = musa::game::load_manifest(dir / name / "musa.toml");
        check(manifest.has_value(), "physics manifest");
        if (!manifest) return;
        std::vector<std::string> logs;
        auto open = [&] {
            return musa::game::Runtime::open(manifest->root, manifest->script, session, [&logs](std::string_view line) { logs.emplace_back(line); }, {.workers = 0, .scene_module = manifest->scene_module, .scene_class = manifest->scene_class, .capacity = manifest->capacity});
        };
        auto a = open();
        if (!a) {
            std::printf("FAIL open physics %s: %s\n", name.c_str(), a.error().c_str());
            ++failures;
            continue;
        }
        const auto step = [](musa::game::Runtime& runtime, int count) {
            for (int i = 0; i < count; ++i) {
                runtime.update({});
                runtime.draw();
            }
        };
        step(**a, 150);
        std::vector<std::uint8_t> snapshot((*a)->state_size());
        check((*a)->save(snapshot).has_value(), (name + ": physics state saves").c_str());
        std::vector<std::uint8_t> end((*a)->state_size()), again((*a)->state_size());
        step(**a, 450);
        check((*a)->save(end).has_value() && !(*a)->faulted(), (name + ": simulation runs").c_str());
        check(end != snapshot, (name + ": the world moved after the snapshot").c_str());
        check((*a)->load(snapshot).has_value(), (name + ": physics state loads").c_str());
        std::vector<std::uint8_t> reloaded((*a)->state_size());
        (void)(*a)->save(reloaded);
        check(reloaded == snapshot, (name + ": save, load, save is identical").c_str());
        step(**a, 450);
        (void)(*a)->save(again);
        check(again == end, (name + ": rollback replays to the same physics state").c_str());
        auto b = open();
        check(b && (*b)->load(snapshot).has_value(), (name + ": a fresh instance loads the state").c_str());
        if (b) {
            step(**b, 450);
            (void)(*b)->save(again);
            check(again == end, (name + ": a fresh instance continues identically").c_str());
            std::printf("     %s state hash %016llx\n", name.c_str(), static_cast<unsigned long long>(fnv(again.data(), again.size())));
        }
        for (const auto& line : logs) std::printf("     log: %s\n", line.c_str());
        if (name == "bowling") {
            check(has_log(logs, "bowling down=") && !has_log(logs, "bowling down=0 ") && !has_log(logs, "own=0"), "the ball knocks pins down and reports collisions");
        } else {
            check(has_log(logs, "2d box=true ball=true type=Vec2 rot=Num mass=1 hits=true"), "2D world follows the requested API");
            check(has_log(logs, "2d destroyed=true gravity=true"), "destroyed worlds stay harmless");
            check(has_log(logs, "euler=true"), "rotation round-trips in the Draw.model order");
            check(has_log(logs, "hinge=true armRot=true"), "hinge limits hold the arm");
        }
    }
    {
        write_file(dir / "join" / "musa.toml", toml);
        write_file(dir / "join" / "scene" / "main.wren", "class Main is Scene {\n  construct new() {\n    super()\n  }\n  update(dt) {\n    Scene.goTo(\"scene/play.wren:Play\")\n  }\n}\n");
        write_file(dir / "join" / "scene" / "play.wren",
            "class Play is Scene {\n  construct new() {\n    super()\n  }\n  setup() {\n    _w = Physics.new()\n    _w.body({\"type\": \"static\", \"size\": [10, 1, 10], \"position\": [0, -0.5, 0]})\n"
            "    _b = _w.body({\"position\": [0, 4, 0], \"rotation\": [0.4, 0.1, 0.2], \"restitution\": 0.5})\n  }\n  world() { _w }\n  save() { [_b.id] }\n  load(state) { _b = _w.find(state[0]) }\n}\n");
        const auto manifest = musa::game::load_manifest(dir / "join" / "musa.toml");
        auto open = [&] {
            return musa::game::Runtime::open(manifest->root, manifest->script, session, [](std::string_view line) { std::printf("     log: %.*s\n", static_cast<int>(line.size()), line.data()); }, {.workers = 0, .scene_module = manifest->scene_module, .scene_class = manifest->scene_class, .capacity = manifest->capacity});
        };
        auto a = open();
        auto b = open();
        check(a && b, "physics join scenes open");
        if (a && b) {
            for (int i = 0; i < 40; ++i) (*a)->update({});
            std::vector<std::uint8_t> snapshot((*a)->state_size()), end((*a)->state_size()), other((*a)->state_size());
            check((*a)->save(snapshot).has_value(), "state in the second scene saves");
            check((*b)->load(snapshot).has_value(), "an instance still on the first scene joins");
            for (int i = 0; i < 120; ++i) {
                (*a)->update({});
                (*b)->update({});
            }
            check((*a)->save(end).has_value() && (*b)->save(other).has_value() && end == other && !(*b)->faulted(), "the joined instance simulates identically");
        }
    }
    {
        write_file(dir / "review" / "musa.toml", toml);
        write_file(dir / "review" / "scene" / "main.wren", R"WREN(
class Main is Scene {
  construct new() {
    super()
  }
  setup() {
    var old = Physics.new()
    old.destroy()
    _w = Physics.new({"fixedStep": 1 / 60})
    Engine.log("handles=%(!old.alive && _w.alive)")
    _floor = _w.body({"type": "static", "size": [10, 1, 10], "position": [0, -0.5, 0]})
    var masked = _w.body({"position": [3, 0.5, 0], "mask": 0xffffff & ~2, "category": 0xffffffff})
    Engine.log("mask=%(masked.mask == 0xfffffd && masked.category == 0xffffffff)")
    masked.mask = 0xffffffff & ~2
    Engine.log("wide=%(masked.mask == ~2 && masked.mask & 2 == 0 && masked.mask & 0xffff == 0xfffd && ~0 == 0xffffffff)")
    masked.mask = 0xfffffd
    _sleeper = _w.body({"position": [-3, 0.5, 0]})
    _ball = _w.body({"shape": "sphere", "radius": 0.5, "position": [0, 3, 0]})
    _ball.on("collision") {|other, contact| Engine.log("landed") }
    _frame = 0
  }
  world() { _w }
  update(dt) {
    _frame = _frame + 1
    if (_frame == 200) {
      Engine.log("asleep=%(_sleeper.sleeping)")
      _ball.destroy()
      _floor.mask = 0
    }
    if (_frame == 260) Engine.log("fell=%(_sleeper.position.y < 0)")
  }
  save() { [_frame] }
  load(state) { _frame = state[0] }
}
)WREN");
        const auto manifest = musa::game::load_manifest(dir / "review" / "musa.toml");
        std::vector<std::string> logs;
        auto a = musa::game::Runtime::open(manifest->root, manifest->script, session, [&logs](std::string_view line) { logs.emplace_back(line); }, {.workers = 0, .scene_module = manifest->scene_module, .scene_class = manifest->scene_class, .capacity = manifest->capacity});
        check(a.has_value(), "physics review scene opens");
        if (a) {
            for (int i = 0; i < 10; ++i) (*a)->update({});
            std::vector<std::uint8_t> snapshot((*a)->state_size());
            (void)(*a)->save(snapshot);
            for (int i = 0; i < 270; ++i) (*a)->update({});
            check((*a)->load(snapshot).has_value(), "physics review state loads");
            for (int i = 0; i < 270; ++i) (*a)->update({});
            const auto count = [&](std::string_view text) { return std::count_if(logs.begin(), logs.end(), [&](const std::string& l) { return l.find(text) != std::string::npos; }); };
            check(count("handles=true") == 1, "a destroyed world handle stays dead");
            check(count("mask=true") == 1, "full width category and mask bits");
            check(count("wide=true") == 1, "high mask bits survive float32 words");
            check(count("asleep=true") == 2 && count("fell=true") == 2, "changing a static mask wakes what rests on it");
            check(count("landed") == 2, "a body handler survives a rollback past its destruction");
        }
    }
    {
        write_file(dir / "canvas" / "musa.toml", toml);
        write_file(dir / "canvas" / "scene" / "main.wren", R"WREN(
class Main is Scene {
  construct new() {
    super()
  }
  setup() {
    _c = Canvas.new(64, 32)
    _c.clear(Vec4.new(0, 0, 1, 1))
    _c.rect(-2, -2, 4, 4, Vec4.new(1, 0, 0, 1))
    _c.rect(62, 30, 100, 100, Vec4.new(1, 0, 0, 0.5))
    _c.text(Font.default(16), "A", 20, 4, Vec4.new(0, 1, 0, 1))
  }
}
)WREN");
        const auto manifest = musa::game::load_manifest(dir / "canvas" / "musa.toml");
        auto a = musa::game::Runtime::open(manifest->root, manifest->script, session, [](std::string_view) {}, {.workers = 0, .scene_module = manifest->scene_module, .scene_class = manifest->scene_class, .capacity = manifest->capacity});
        check(a.has_value(), "canvas scene opens");
        if (a) {
            const musa::assets::TextureData* canvas = nullptr;
            for (musa::assets::TextureId id = 1; id < 64; ++id) {
                const auto* t = (*a)->library().texture(id);
                if (t && t->revision) canvas = t;
            }
            check(canvas && canvas->width == 64 && canvas->height == 32, "canvas is a texture");
            if (canvas) {
                const auto at = [&](int x, int y) {
                    std::uint16_t v = 0;
                    std::memcpy(&v, &canvas->bytes[static_cast<std::size_t>(y * 64 + x) * 2], 2);
                    return v;
                };
                int inked = 0;
                for (int y = 4; y < 24; ++y)
                    for (int x = 20; x < 32; ++x) inked += (at(x, y) & 0x07E0) > 0x0200;
                check(at(0, 0) == 0xF800 && at(1, 1) == 0xF800 && at(2, 2) == 0x001F, "canvas rect clips at the origin");
                check((at(63, 31) >> 11) > 12 && (at(63, 31) & 31u) > 12, "canvas rect blends alpha");
                check(inked > 10, "canvas text leaves ink");
            }
        }
    }
    {
        write_file(dir / "canvas" / "scene" / "main.wren", R"WREN(
class Main is Scene {
  construct new() {
    super()
  }
  setup() {
    var plain = Font.default(24)
    var shade = Vec4.new(0.5, 0, 0.2, 1)
    var styled = plain.shadow(-3, 2, shade).shadow(3, 2, Vec4.new(0, 0.5, 1, 1))
    if (plain.shadow(-3, 2, shade).id != plain.shadow(-3, 2, shade).id) Fiber.abort("styled fonts must be shared")
    if (styled.id == plain.id || styled.width("AV") != plain.width("AV")) Fiber.abort("styled font")
    var a = Canvas.new(128, 64)
    var b = Canvas.new(128, 64)
    a.text(styled, "AV", 20, 10, Vec4.white)
    b.text(plain, "AV", 17, 12, shade)
    b.text(plain, "AV", 23, 12, Vec4.new(0, 0.5, 1, 1))
    b.text(plain, "AV", 20, 10, Vec4.white)
    Draw.text(styled, "AV", 0, 0, Vec4.white)
  }
}
)WREN");
        const auto manifest = musa::game::load_manifest(dir / "canvas" / "musa.toml");
        std::vector<std::string> logs;
        auto a = musa::game::Runtime::open(manifest->root, manifest->script, session, [&logs](std::string_view line) { logs.emplace_back(line); }, {.workers = 0, .scene_module = manifest->scene_module, .scene_class = manifest->scene_class, .capacity = manifest->capacity});
        check(a.has_value(), "styled font scene opens");
        if (a) {
            std::vector<const musa::assets::TextureData*> canvases;
            for (musa::assets::TextureId id = 1; id < 64; ++id) {
                const auto* t = (*a)->library().texture(id);
                if (t && t->revision) canvases.push_back(t);
            }
            check(canvases.size() == 2 && worst_rgb565_step(*canvases[0], *canvases[1]) <= 2, "styled canvas text matches its layers drawn one by one");
        }
    }
    std::filesystem::remove_all(dir);
}

int log_index(const std::vector<std::string>& logs, const std::string& text, std::size_t from = 0) {
    for (std::size_t i = from; i < logs.size(); ++i) if (logs[i].find(text) != std::string::npos) return static_cast<int>(i);
    return -1;
}

int log_count(const std::vector<std::string>& logs, const std::string& text) {
    int n = 0;
    for (const auto& line : logs) if (line.find(text) != std::string::npos) ++n;
    return n;
}

void transition_tests() {
    const std::filesystem::path dir = std::filesystem::temp_directory_path() / "musa_transition_tests";
    std::filesystem::remove_all(dir);
    FakeSession session;

    auto make = [&](const std::string& name, const std::string& entry_body, const std::vector<std::pair<std::string, std::string>>& extra) {
        const std::filesystem::path root = dir / name;
        write_file(root / "musa.toml", "[musa.options]\nscene=\"scene/main.wren:Main\"\n");
        write_file(root / "scene" / "main.wren", "class Main is Scene {\n  construct new() {\n    super()\n  }\n" + entry_body + "}\n");
        for (const auto& [file, text] : extra) write_file(root / file, text);
        return musa::game::load_manifest(root / "musa.toml");
    };
    auto open = [&](const musa::Result<musa::game::Manifest>& m, std::vector<std::string>& logs) {
        return musa::game::Runtime::open(m->root, m->script, session, [&logs](std::string_view line) { logs.emplace_back(line); }, {.workers = 0, .scene_module = m->scene_module, .scene_class = m->scene_class, .capacity = m->capacity});
    };
    auto scene_file = [](const std::string& name, const std::string& body, const std::string& imports = "") {
        return imports + "class " + name + " is Scene {\n  construct new() {\n    super()\n  }\n" + body + "}\n";
    };

    const std::string a_body =
        "  setup() {\n    _n = 0\n    Engine.log(\"A setup\")\n  }\n"
        "  update(dt) {\n"
        "    _n = _n + 1\n"
        "    Engine.log(\"A tick %(_n)\")\n"
        "    if (_n == 2) {\n"
        "      Scene.goTo(\"scene/c.wren:C\", {\"n\": 1})\n"
        "      Scene.goTo(\"scene/b.wren:B\", {\"n\": 3})\n"
        "      Engine.log(\"A after goTo\")\n"
        "    }\n"
        "  }\n"
        "  leave() {\n    Engine.log(\"A leave\")\n  }\n";
    const std::string b_body =
        "  setup() {\n    Engine.log(\"B setup n=%(params[\"n\"]) res=%(Res.v)\")\n  }\n"
        "  update(dt) {\n    Engine.log(\"B tick\")\n    if (params.containsKey(\"again\") && params[\"again\"]) Scene.goTo(\"scene/b.wren:B\", {\"n\": 9, \"again\": false})\n  }\n"
        "  leave() {\n    Engine.log(\"B leave\")\n  }\n";
    const std::string res = "class Res {\n  static v { __v }\n  static setup() {\n    __v = 42\n    Engine.log(\"Res setup\")\n  }\n}\n";

    std::vector<std::pair<std::string, std::string>> files{
        {"scene/a.wren", scene_file("A", a_body)},
        {"scene/b.wren", scene_file("B", b_body, "import \"lib/res\" for Res\n")},
        {"scene/c.wren", scene_file("C", "  setup() {\n    Engine.log(\"C setup\")\n  }\n")},
        {"lib/res.wren", res},
    };
    auto m1 = make("t1", "  update(dt) {\n    Scene.goTo(\"scene/a.wren:A\")\n  }\n", files);
    std::vector<std::string> l1;
    auto r1 = open(m1, l1);
    check(r1.has_value(), "transition game opens");
    if (!r1) {
        std::printf("     %s\n", r1.error().c_str());
        return;
    }
    check(log_count(l1, "Res setup") == 0, "a class only reachable through goTo is not loaded at open");
    run_frames(**r1, 0, 6);
    const int ia_setup = log_index(l1, "A setup");
    const int ia_after = log_index(l1, "A after goTo");
    const int ia_leave = log_index(l1, "A leave");
    const int ib_setup = log_index(l1, "B setup n=3 res=42");
    check(ia_setup >= 0 && ib_setup >= 0, "goTo with params: B reads params[n] in setup");
    check(ia_after >= 0 && ia_after < ia_leave && ia_leave < ib_setup, "leave() of the old scene runs before setup() of the new one, after the rest of update");
    check(log_count(l1, "A tick") == 2 && log_index(l1, "A tick 3") < 0, "the old scene stops updating after the tick that called goTo");
    check(log_count(l1, "C setup") == 0 && log_count(l1, "B tick") == 3, "last goTo of the tick wins");
    check(log_count(l1, "Res setup") == 1 && log_index(l1, "Res setup") < ib_setup, "static setup of a class loaded by the transition runs once before the scene setup");
    check(!(*r1)->faulted(), "transition game does not fault");

    auto failing = [&](const std::string& name, const std::string& call, const std::string& message, const std::vector<std::pair<std::string, std::string>>& more) {
        auto fm = make(name, "  update(dt) {\n    " + call + "\n  }\n", more);
        std::vector<std::string> fl;
        auto fr = open(fm, fl);
        if (!fr) {
            check(false, ("opens " + name).c_str());
            return;
        }
        run_frames(**fr, 0, 2);
        check((*fr)->faulted() && log_index(fl, message) >= 0, ("goTo failure: " + message).c_str());
        if (log_index(fl, message) < 0) for (const auto& line : fl) std::printf("     %s\n", line.c_str());
    };
    failing("f1", "Scene.goTo(\"scene/none.wren:X\")", "scene class X not found in module scene/none", {});
    failing("f2", "Scene.goTo(\"scene/c.wren:Nope\")", "scene class Nope not found in module scene/c", {{"scene/c.wren", scene_file("C", "")}});
    failing("f3", "Scene.goTo(\"scene/p.wren:P\")", "P must extend Scene", {{"scene/p.wren", "class P {\n  construct new() {}\n}\n"}});
    failing("f4", "Scene.goTo(\"scene/q.wren:Q\")", "Q needs construct new() { super() }", {{"scene/q.wren", "class Q is Scene {}\n"}});
    failing("f5", "Scene.goTo(\"nothing\")", "Scene.goTo expects", {});
    failing("f6", "Scene.goTo(\"scene/c.wren:C\", {\"f\": Fn.new { 1 }})", "accepts only null, bool, number, string, List and Map (got Fn)", {{"scene/c.wren", scene_file("C", "")}});
    failing("f7", "Scene.goTo(\"scene/c.wren:C\", {\"l\": [1, {\"o\": Vec2.new(1, 2)}]})", "(got Vec2)", {{"scene/c.wren", scene_file("C", "")}});
    failing("f8", "Scene.goTo(\"scene/c.wren:C\", {1: 2})", "map keys must be strings", {{"scene/c.wren", scene_file("C", "")}});
    failing("f9", "Scene.goTo(\"scene/c.wren:C\", 5)", "params must be a Map", {{"scene/c.wren", scene_file("C", "")}});

    const std::string s_body =
        "  setup() {\n    Game.shared[\"score\"] = 5\n    Game.shared[\"tags\"] = [\"x\", {\"k\": true}]\n  }\n"
        "  update(dt) {\n    Scene.goTo(\"scene/p.wren:P\", {\"name\": \"zed\", \"list\": [1, 2, null], \"deep\": {\"b\": 2, \"a\": 1}})\n  }\n";
    const std::string p_body =
        "  setup() {\n    _c = 0\n  }\n"
        "  update(dt) {\n"
        "    _c = _c + 1\n"
        "    Game.shared[\"score\"] = Game.shared[\"score\"] + 1\n"
        "    Engine.log(\"P tick c=%(_c) name=%(params[\"name\"]) list=%(params[\"list\"]) a=%(params[\"deep\"][\"a\"]) score=%(Game.shared[\"score\"]) tags=%(Game.shared[\"tags\"][1][\"k\"])\")\n"
        "    if (_c == 5) Scene.goTo(\"scene/b.wren:B\", {\"n\": 1})\n"
        "  }\n"
        "  leave() {\n    Engine.log(\"P leave\")\n  }\n"
        "  save() {\n    return [_c]\n  }\n"
        "  load(state) {\n    _c = state[0]\n    Engine.log(\"P load %(state)\")\n  }\n";
    std::vector<std::pair<std::string, std::string>> sfiles{
        {"scene/p.wren", scene_file("P", p_body)},
        {"scene/b.wren", scene_file("B", b_body, "import \"lib/res\" for Res\n")},
        {"lib/res.wren", res},
    };
    auto m2 = make("t2", s_body, sfiles);
    std::vector<std::string> l2;
    auto r2 = open(m2, l2);
    check(r2.has_value(), "save/load transition game opens");
    if (!r2) return;
    run_frames(**r2, 0, 4);
    check(log_index(l2, "P tick c=3 name=zed list=[1, 2, null] a=1 score=8 tags=true") >= 0, "params and Game.shared reach the new scene and persist");
    std::vector<std::uint8_t> state((*r2)->state_size());
    check((*r2)->save(state).has_value(), "state of a scene with params saves");
    run_frames(**r2, 4, 9);
    check(log_index(l2, "B setup n=1") >= 0 && log_index(l2, "P leave") >= 0, "scene P handed over to B");
    check(log_count(l2, "B tick") >= 1, "B is the active scene before loading");

    l2.clear();
    check((*r2)->load(state).has_value(), "state loads back across scenes");
    check(log_index(l2, "P load [3]") >= 0 && log_index(l2, "B leave") < 0, "load goes back to P without calling leave() and hands scene.load the state");
    run_frames(**r2, 9, 10);
    check(log_index(l2, "P tick c=4 name=zed list=[1, 2, null] a=1 score=") >= 0 && log_count(l2, "B tick") == 0, "restored scene has its params, shared and state");
    const int score_line = log_index(l2, "score=");
    check(score_line >= 0 && l2[score_line].find("score=9 ") != std::string::npos, "Game.shared is restored with the saved value");

    std::vector<std::string> l3;
    auto r3 = open(m2, l3);
    check(r3.has_value() && log_count(l3, "P tick") == 0, "fresh runtime starts in the entry scene");
    if (r3) {
        check((*r3)->load(state).has_value(), "a fresh runtime loads the state of another scene");
        check(log_count(l3, "P load [3]") == 1 && log_index(l3, "Main leave") < 0, "fresh runtime switches to the saved scene without leave()");
        run_frames(**r3, 9, 10);
        check(log_index(l3, "P tick c=4 name=zed list=[1, 2, null] a=1 score=9 tags=true") >= 0, "fresh runtime ends in the saved scene with params and shared");
        std::vector<std::uint8_t> again((*r3)->state_size());
        (void)(*r3)->save(again);
        std::vector<std::uint8_t> reference((*r2)->state_size());
        (void)(*r2)->save(reference);
        check(fnv(again.data(), again.size()) == fnv(reference.data(), reference.size()), "both runtimes save identical bytes after the same frames");
    }

    auto m4 = make("t4", "  update(dt) {\n    Scene.goTo(\"scene/b.wren:B\", {\"n\": 1, \"again\": true})\n  }\n", sfiles);
    std::vector<std::string> l4;
    auto r4 = open(m4, l4);
    if (r4) {
        run_frames(**r4, 0, 4);
        check(log_count(l4, "B setup") == 2 && log_count(l4, "B leave") == 1 && log_count(l4, "Res setup") == 1, "goTo to the same scene restarts it, new setups only run once");
        check(log_index(l4, "B setup n=9") >= 0, "restart receives the new params");
    }

    std::filesystem::remove_all(dir);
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


std::string read_text(const std::filesystem::path& path) {
    std::ifstream in(path, std::ios::binary);
    return std::string{std::istreambuf_iterator<char>(in), std::istreambuf_iterator<char>()};
}

void replace_once(const std::filesystem::path& path, const std::string& from, const std::string& to) {
    std::string text = read_text(path);
    const auto at = text.find(from);
    if (at == std::string::npos) {
        std::printf("FAIL patch target missing in %s\n", path.string().c_str());
        ++failures;
        return;
    }
    text.replace(at, from.size(), to);
    write_file(path, text);
}

std::string active_scene(musa::game::Runtime& runtime) {
    std::vector<std::uint8_t> state(runtime.state_size());
    if (!runtime.save(state)) return "";
    const std::string blob(state.begin(), state.end());
    for (const char* name : {"scene/title.wren:TitleScene", "scene/gameplay.wren:GameplayScene", "scene/gameover.wren:GameOverScene", "scene/hangar.wren:HangarScene"}) {
        if (blob.find(name) != std::string::npos) return name;
    }
    return "";
}

void put_le(std::string& out, std::uint32_t value, int bytes) {
    for (int i = 0; i < bytes; ++i) out += static_cast<char>((value >> (8 * i)) & 0xff);
}

std::string raw_deflate(const std::string& text) {
    z_stream stream{};
    if (deflateInit2(&stream, 6, Z_DEFLATED, -MAX_WBITS, 8, Z_DEFAULT_STRATEGY) != Z_OK) return {};
    std::string out(deflateBound(&stream, static_cast<unsigned long>(text.size())), '\0');
    stream.next_in = reinterpret_cast<Bytef*>(const_cast<char*>(text.data()));
    stream.avail_in = static_cast<std::uint32_t>(text.size());
    stream.next_out = reinterpret_cast<std::uint8_t*>(out.data());
    stream.avail_out = static_cast<std::uint32_t>(out.size());
    deflate(&stream, Z_FINISH);
    out.resize(stream.total_out);
    deflateEnd(&stream);
    return out;
}

void write_zip(const std::filesystem::path& path, const std::vector<std::pair<std::string, std::string>>& files, bool deflate) {
    std::string body, directory;
    for (const auto& [name, text] : files) {
        const std::string data = deflate ? raw_deflate(text) : text;
        const std::uint32_t crc = crc32(0, reinterpret_cast<const std::uint8_t*>(text.data()), static_cast<std::uint32_t>(text.size()));
        const auto offset = static_cast<std::uint32_t>(body.size());
        auto sizes = [&](std::string& out) {
            put_le(out, deflate ? 8 : 0, 2);
            put_le(out, 0, 4);
            put_le(out, crc, 4);
            put_le(out, static_cast<std::uint32_t>(data.size()), 4);
            put_le(out, static_cast<std::uint32_t>(text.size()), 4);
            put_le(out, static_cast<std::uint32_t>(name.size()), 2);
        };
        put_le(body, 0x04034b50u, 4);
        put_le(body, 20, 2);
        put_le(body, 0, 2);
        sizes(body);
        put_le(body, 0, 2);
        body += name + data;
        put_le(directory, 0x02014b50u, 4);
        put_le(directory, 20, 2);
        put_le(directory, 20, 2);
        put_le(directory, 0, 2);
        sizes(directory);
        put_le(directory, 0, 4);
        put_le(directory, 0, 4);
        put_le(directory, 0, 4);
        put_le(directory, offset, 4);
        directory += name;
    }
    std::string end;
    put_le(end, 0x06054b50u, 4);
    put_le(end, 0, 4);
    put_le(end, static_cast<std::uint32_t>(files.size()), 2);
    put_le(end, static_cast<std::uint32_t>(files.size()), 2);
    put_le(end, static_cast<std::uint32_t>(directory.size()), 4);
    put_le(end, static_cast<std::uint32_t>(body.size()), 4);
    put_le(end, 0, 2);
    write_file(path, body + directory + end);
}

void audio_tests() {
    using namespace musa;
    const std::filesystem::path dir = std::filesystem::path{MUSA_FIXTURES_DIR}.parent_path() / "audio";
    auto block = [](audio::Mixer& mixer, int frames = 60) {
        std::vector<std::int16_t> all, one(735 * 2);
        for (int i = 0; i < frames; ++i) {
            mixer.render(one);
            all.insert(all.end(), one.begin(), one.end());
        }
        return all;
    };
    auto peak = [](const std::vector<std::int16_t>& samples) {
        int top = 0;
        for (const auto s : samples) top = std::max(top, std::abs(static_cast<int>(s)));
        return top;
    };
    auto note = [&](bool fm) {
        audio::Mixer mixer;
        check(mixer.configure(fm, {}).has_value(), "mixer configures");
        const std::uint8_t on[] = {0x90, 60, 110};
        check(mixer.midi(on).has_value(), "live note is accepted");
        return block(mixer);
    };
    const auto wavetable = note(false), fm = note(true);
    check(peak(wavetable) > 500 && peak(fm) > 500, "live notes are audible in wavetable and FM");
    check(wavetable != fm, "FM and wavetable sound different");

    const std::string song{"MThd\0\0\0\6\0\0\0\1\0\x60MTrk\0\0\0\x0c\0\x90\x3c\x64\x81\x40\x80\x3c\0\0\xff\x2f\0", 34};
    audio::Mixer mixer;
    const auto midi_id = mixer.load("a.mid", {song.begin(), song.end()}, true);
    check(midi_id && mixer.music(*midi_id, 1.0f, false).has_value(), "midi file opens");
    check(peak(block(mixer)) > 500, "midi file plays");
    block(mixer, 300);
    check(peak(block(mixer, 5)) < 50, "midi file ends");
    check(midi_id && mixer.music(*midi_id, 1.0f, false).has_value() && peak(block(mixer)) > 500, "midi file plays again after ending");

    for (const char* name : {"tone.ogg", "tone.mp3"}) {
        auto bytes = read_file(dir / name);
        check(bytes.has_value(), "audio fixture exists");
        if (!bytes) continue;
        audio::Mixer player;
        const auto streamed = player.load(name, *bytes, true);
        check(streamed.has_value(), (std::string{name} + " loads as music").c_str());
        if (!streamed) continue;
        check(player.music(*streamed, 1.0f, false).has_value() && peak(block(player, 6)) > 1000, (std::string{name} + " streams").c_str());
        block(player, 60);
        check(peak(block(player, 5)) == 0 && !player.music_playing(), (std::string{name} + " ends").c_str());
        check(player.music(*streamed, 1.0f, true).has_value() && peak(block(player, 90)) > 1000 && peak(block(player, 5)) > 1000, (std::string{name} + " loops").c_str());
        player.volume("music", 0.0f);
        check(peak(block(player, 5)) == 0, (std::string{name} + " follows the channel volume").c_str());
        const auto id = player.load(name, *bytes, false);
        check(id.has_value() && player.find(name, false) == *id, (std::string{name} + " loads as a sound").c_str());
        for (std::size_t cut = 0; cut < bytes->size(); cut += 97) {
            (void)player.load("cut" + std::to_string(cut), {bytes->begin(), bytes->begin() + static_cast<std::ptrdiff_t>(cut)}, false);
        }
    }

    std::string wav{"RIFF\x2c\0\0\0WAVEfmt \x10\0\0\0\x01\0\x01\0\x22\x56\0\0\x44\xac\0\0\x02\0\x10\0" "data\x08\0\0\0\0\x40\0\x40\0\x40\0\x40", 52};
    audio::Mixer effects;
    const auto id = effects.load("a.wav", {wav.begin(), wav.end()}, false);
    check(id.has_value(), "wav loads");
    if (id) {
        effects.play(*id, {.pan = -1.0f});
        const auto out = block(effects, 1);
        check(out[0] == 16384 && out[1] == 0 && out[14] == 16384 && out[20] == 0, "wav is resampled and panned");
        effects.set_audible(false);
        effects.play(*id, {});
        check(peak(block(effects, 1)) == 0, "nothing is queued while the frontend discards audio");
    }
    const auto first = audio::synthesize({.wave = audio::Wave::Noise}), again = audio::synthesize({.wave = audio::Wave::Noise});
    check(!first.empty() && first == again && peak(first) > 1000, "synthesized effects are reproducible");

    const std::filesystem::path font{"/usr/share/sounds/sf2/TimGM6mb.sf2"};
    if (std::filesystem::exists(font)) {
        audio::Mixer with_font;
        auto bytes = read_file(font);
        check(bytes && with_font.configure(false, std::move(*bytes)).has_value(), "system sf2 loads");
        const std::uint8_t on[] = {0x90, 60, 110};
        (void)with_font.midi(on);
        const auto out = block(with_font);
        check(peak(out) > 500 && out != wavetable, "sf2 replaces the built-in instruments");
    }
    const auto csv = assets::parse_midicsv("# comment\n0, 0, Header, 1, 2, 480\n1, 0, Title_t, \"a, b\"\n1, 0, Note_on_c, 0, 60, 90\r\nprogram_c, 9, 5\n2, 96, Pitch_bend_c, 1, 8192\n");
    check(csv && csv->size() == 3, "midi csv skips comments and meta records");
    if (csv && csv->size() == 3) {
        check((*csv)[0].bytes == std::array<std::uint8_t, 3>{0x90, 60, 90} && (*csv)[1].size == 2 && (*csv)[1].bytes[0] == 0xC9, "midi csv note and program");
        check((*csv)[2].bytes == std::array<std::uint8_t, 3>{0xE1, 0, 64}, "midi csv pitch bend");
    }
    for (const char* line : {"1, 0, Note_on_c, 16, 60, 90", "1, 0, Note_on_c, 0, 200, 90", "1, 0, Note_on_c, 0, 60", "1, 0, Note_on_c, 0, 60, 90, 1", "1, Note_on_c, 0, 60, 90", "boom"}) {
        check(!assets::parse_midicsv(line), (std::string{"midi csv rejects "} + line).c_str());
    }

    struct Chip final : audio::SoundSink {
        std::string calls;
        bool store(std::uint32_t id, std::span<const std::int16_t>, unsigned) override { return id == 1; }
        void play(std::uint32_t, const std::string& group, float, float, float, bool, std::size_t) override { calls += "play " + group + ";"; }
        void adjust(std::uint32_t, float, float, float) override { calls += "adjust;"; }
        void stop(std::uint32_t) override { calls += "stop;"; }
        void pause(std::uint32_t, bool) override { calls += "pause;"; }
        void loop(std::uint32_t, bool) override { calls += "loop;"; }
        void level(const std::string& group, float) override { calls += "level " + group + ";"; }
    } chip;
    audio::Mixer routed;
    routed.route_sounds(&chip);
    const auto taken = routed.add(std::vector<std::int16_t>(64, 8000));
    const auto refused = routed.add(std::vector<std::int16_t>(64, 8000));
    routed.play(*taken, {});
    routed.adjust(*taken, 1.0f, 0.0f, 1.0f);
    routed.pause(*taken, true);
    routed.loop(*taken, true);
    routed.stop(*taken);
    routed.volume("sfx", 0.5f);
    check(chip.calls == "play sfx;adjust;pause;loop;stop;level sfx;", "a routed sound is handed to the sound chip");
    std::vector<std::int16_t> silent(64);
    routed.play(*refused, {});
    routed.render(silent);
    check(silent[0] != 0, "a sound the chip refuses is still mixed in software");

    audio::Mixer broken;
    check(!broken.configure(false, std::vector<std::uint8_t>(64, 7)).has_value(), "a bad soundfont is reported");

    const std::filesystem::path game = std::filesystem::temp_directory_path() / "musa_audio";
    std::filesystem::remove_all(game);
    write_file(game / "musa.toml", "[musa.options]\nscene=\"scene/main.wren:Main\"\naudio_use_fm=true\n");
    std::filesystem::create_directories(game);
    std::filesystem::copy_file(dir / "tone.ogg", game / "tone.ogg");
    write_file(game / "scene" / "main.wren",
        "class Main is Scene {\n"
        "  construct new() { super() }\n"
        "  setup() {\n"
        "    _jump = Audio.new({\"wave\": \"square\", \"from\": 300, \"to\": 900})\n"
        "    Audio.setChannel(\"music\", \"volume\", 50)\n"
        "    Audio.setChannel(9, \"volume\", 70)\n"
        "    Audio.setChannel(\"sfx\", \"limit\", 4)\n"
        "    Audio.midi(\"Program_c, 0, 80\\nNote_on_c, 0, 61, 100\\nNote_on_c, 9, 36, 127\")\n"
        "    Audio.midi(\"1, 0, Pitch_bend_c, 0, 12288\\nControl_c, 0, 7, 100\\nNote_off_c, 9, 36, 0\")\n"
        "    Audio.midi(\"Note_on_c\", 0, 62, 90)\n"
        "    Audio.midi(\"pitch_bend_c\", 0, 8192)\n"
        "    Audio.midi(\"Program_c\", 1, 12)\n"
        "    Engine.log(\"fields %(Fiber.new { Audio.midi(\"Note_on_c\", 0, 200, 1) }.try() != null) %(Fiber.new { Audio.midi(\"Program_c\", 0, 1, 2) }.try() != null)\")\n"
        "    _jump.play(100, 0.5)\n"
        "    Audio.new(\"tone.ogg\", \"music\").play(100, 1)\n"
        "    var rng = Math.random({\"seed\": 7, \"min\": 1, \"max\": 2})\n"
        "    var first = rng.toNum\n"
        "    rng.setSeed(7)\n"
        "    Engine.log(\"rng %(rng.toNum == first) %(first >= 1 && first < 2) %(Math.random(5, 5)) %(Math.random() < 1)\")\n"
        "    var bell = Math.random({\"distribution\": \"normal\", \"mean\": 50, \"stddev\": 10, \"seed\": 1234})\n"
        "    var sum = 0\n"
        "    for (i in 0...2000) sum = sum + bell.toNum\n"
        "    Engine.log(\"bell %((sum / 2000 - 50).abs < 1)\")\n"
        "    var copy = Rng.fromSerialized(bell.toSerialized())\n"
        "    Engine.log(\"copy %(copy.toNum == bell.toNum)\")\n"
        "    var known = Rng.fromSerialized([1, 0, 2, 0, 3, 0, 4, 0, false, 0, 1, 0, 1])\n"
        "    Engine.log(\"xoshiro %(known.toNum * 16777216 == 0 && known.toNum * 16777216 == 48 && known.toNum * 16777216 == 98352 && known.toNum * 16777216 == 106588 && known.toNum * 16777216 == 155780 && known.toNum * 16777216 == 4454526 && known.toNum * 16777216 == 12798094 && known.toNum * 16777216 == 16055592)\")\n"
        "    Math.setSeed(42)\n"
        "    var one = [Math.random(), Math.random(100), Math.random(), Math.random(100), Math.random(), Math.random(100)]\n"
        "    Math.setSeed(42)\n"
        "    var two = [Math.random(), Math.random(100), Math.random()]\n"
        "    var held = Random.state\n"
        "    two.addAll([Math.random(100), Math.random(), Math.random(100)])\n"
        "    Random.state = held\n"
        "    Engine.log(\"seeded %(one.toString == two.toString) %(Math.random(100) == one[3])\")\n"
        "    var fanfare = Audio.new([{\"from\": 523, \"release\": 0.02}, {\"volume\": 0, \"hold\": 0.05}, {\"wave\": \"sine\", \"from\": 784, \"to\": rng}])\n"
        "    fanfare.play()\n"
        "    Engine.log(\"chained\")\n"
        "    Audio.new({\"wave\": \"noise\", \"lowpass\": 2000, \"lowpassTo\": 200, \"highpass\": rng}).play()\n"
        "    Engine.log(\"filtered\")\n"
        "    Engine.log(\"looped=%(Audio.new({\"from\": 100, \"loop\": true}).loop)\")\n"
        "    var wood = {\"modes\": [[336, 0.032, 44], [443, 0.045, 37]], \"hardness\": 0.5}\n"
        "    Audio.new(wood).play()\n"
        "    Audio.new([wood, {\"from\": 200}]).play()\n"
        "    Engine.log(\"modal ready\")\n"
        "    var roll = Audio.new({\"from\": 200, \"loop\": true})\n"
        "    roll.play(0)\n"
        "    roll.adjust(50)\n"
        "    roll.adjust(50, -1)\n"
        "    roll.adjust(0, 0, 1.5)\n"
        "    roll.stop()\n"
        "    Engine.log(\"adjust ready\")\n"
        "    _jump.play(100, 0, rng)\n"
        "    Engine.log(\"audio ready\")\n"
        "  }\n"
        "  update(dt) {}\n"
        "}\n");
    auto manifest = game::load_manifest(game / "musa.toml");
    check(manifest && manifest->audio_use_fm, "audio_use_fm is read");
    if (!manifest) return;
    FakeSession session;
    std::vector<std::string> logs;
    auto runtime = game::Runtime::open(manifest->root, manifest->script, session, [&](std::string_view line) { logs.emplace_back(line); }, {.workers = 0, .scene_module = manifest->scene_module, .scene_class = manifest->scene_class, .audio_use_fm = true});
    check(runtime.has_value(), "audio script opens");
    if (!runtime) {
        std::printf("     %s\n", runtime.error().c_str());
        return;
    }
    run_frames(**runtime, 0, 2);
    for (const auto& line : logs) std::printf("     log: %s\n", line.c_str());
    std::vector<std::int16_t> out(735 * 2);
    (*runtime)->render_audio(out);
    check(has_log(logs, "audio ready") && !(*runtime)->faulted() && peak(out) > 500, "wren audio API plays");
    check(has_log(logs, "rng true true 5 true") && has_log(logs, "bell true") && has_log(logs, "copy true"), "Math.random and Rng");
    check(has_log(logs, "xoshiro true"), "Rng follows xoshiro128+");
    check(has_log(logs, "seeded true true"), "Math.random shares one seeded state");
    check(has_log(logs, "chained"), "a list of steps becomes one sound");
    check(has_log(logs, "filtered"), "a synth map accepts lowpass and highpass");
    const auto roughness = [](float lowpass, float highpass) {
        musa::audio::Effect effect{musa::audio::Wave::Noise, 8000, 8000, 0, 0.1f, 0, 0.5f, 0.5f, lowpass, lowpass, highpass, highpass};
        const auto pcm = musa::audio::synthesize(effect);
        long jumps = 0, body = 0;
        for (std::size_t i = 2; i < pcm.size(); i += 2) {
            jumps += std::abs(pcm[i] - pcm[i - 2]);
            body += std::abs(pcm[i]);
        }
        return static_cast<double>(jumps) / static_cast<double>(body);
    };
    check(roughness(500, 0) < roughness(0, 0) * 0.5, "lowpass softens noise");
    check(roughness(0, 4000) > roughness(0, 0), "highpass keeps the sharp part");
    check(has_log(logs, "looped=true"), "a synth map can ask to loop");
    check(has_log(logs, "fields true true"), "midi takes fields and rejects bad ones");
    check(has_log(logs, "modal ready"), "a synth map accepts modes, alone or chained");
    check(has_log(logs, "adjust ready"), "a playing sound can be adjusted from a script");
    {
        musa::audio::Mixer mixer;
        const auto id = mixer.add(std::vector<std::int16_t>(2000, 10000));
        check(id.has_value(), "mixer takes samples");
        std::vector<std::int16_t> block(2000);
        mixer.play(*id, {.volume = 1.0f, .loop = true});
        mixer.render(block);
        check(block[0] == 10000 && block[1999] == 10000, "a voice starts at its volume");
        mixer.adjust(*id, 0.5f, 0.0f, 2.0f);
        mixer.render(block);
        int jump = 0;
        for (std::size_t i = 2; i < block.size(); i += 2) jump = std::max(jump, std::abs(block[i] - block[i - 2]));
        check(block[0] > 9900 && block[1998] == 5000 && block[1999] == 5000 && jump <= 20, "adjust ramps a playing voice without restarting it");
        mixer.adjust(*id, 0.5f, 1.0f, 1.0f);
        mixer.render(block);
        check(block[1998] == 0 && block[1999] == 5000, "adjust moves the pan");
        mixer.adjust(*id + 1, 1.0f, 0.0f, 1.0f);
        mixer.set_audible(false);
        mixer.adjust(*id, 1.0f, 0.0f, 1.0f);
        mixer.render(block);
        check(block[1998] == 10000, "the latest adjust wins even while resimulating");
    }
    {
        const musa::audio::Modal toc{{{210.25f, 0.04081f, 19.5988f}, {226.18f, 0.03536f, 22.8056f}, {240.49f, 0.04342f, 15.2573f}, {248.26f, 0.04180f, 17.2206f}, {263.11f, 0.03491f, 22.3806f}, {276.32f, 0.03335f, 18.0802f}, {305.37f, 0.04155f, 16.0086f}, {276.80f, 0.03793f, 15.0997f}, {306.27f, 0.03529f, 24.5071f}, {319.45f, 0.03923f, 19.7107f}, {336.19f, 0.03218f, 44.1912f}, {354.79f, 0.03057f, 27.5355f}, {379.87f, 0.03623f, 43.4841f}, {390.29f, 0.03717f, 27.0711f}, {396.23f, 0.04446f, 28.4273f}, {443.29f, 0.04510f, 37.5682f}, {456.93f, 0.03940f, 34.4525f}, {372.06f, 0.03031f, 37.5566f}}};
        const auto pcm = musa::audio::synthesize(toc);
        constexpr std::pair<std::size_t, int> approved[] = {{0, 164}, {1, 6370}, {5, 19911}, {20, 27199}, {50, 26488}, {96, 27032}, {97, 26491}, {150, -24112},
                                                             {200, 8156}, {300, 3677}, {400, -1062}, {500, -344}, {650, 1700}, {800, -529}, {1000, -118}, {1200, 56}, {1500, 12}, {1800, -7}};
        int worst = 0;
        for (const auto& [at, value] : approved) worst = std::max(worst, at * 2 < pcm.size() ? std::abs(pcm[at * 2] - value) : 32767);
        double energy = 0.0;
        for (std::size_t i = 0; i < pcm.size(); i += 2) energy += static_cast<double>(pcm[i]) * pcm[i];
        std::printf("     modal toc: worst sample error %d, rms sum %.1f\n", worst, std::sqrt(energy));
        check(worst <= 60 && std::abs(std::sqrt(energy) - 318218.0) < 600.0, "modal synthesis matches the approved recording");
        check(pcm == musa::audio::synthesize(toc), "modal synthesis is reproducible");
        musa::audio::Modal hard = toc;
        hard.hardness = 1.0f;
        check(musa::audio::synthesize(hard) != pcm, "hardness adds a click");
    }
    math::Random lanes{9};
    math::Random::State words = lanes.state();
    bool follows = true;
    for (int round = 0; round < 5; ++round) {
        for (unsigned lane = 0; lane < 4; ++lane) {
            std::uint32_t s[4] = {words.word[0][lane], words.word[1][lane], words.word[2][lane], words.word[3][lane]};
            for (int i = 0; i < round; ++i) math::xoshiro128_advance(s);
            follows = follows && lanes.next() == s[0] + s[3];
        }
    }
    check(follows, "the four SIMD lanes match scalar xoshiro128+");
    check(has_log(logs, "warning: pan and pitch") && !(*runtime)->faulted(), "unsupported features only warn");

    write_file(game / "musa.toml", "[musa.options]\nscene=\"scene/main.wren:Main\"\naudio_use_fm=true\nsoundfont=\"a.sf2\"\n");
    check(!game::load_manifest(game / "musa.toml"), "soundfont conflicts with audio_use_fm");
}

void content_tests() {
    const std::filesystem::path dir = std::filesystem::temp_directory_path() / "musa_content";
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir / "foo");
    const std::string toml = "[musa.options]\nscene=\"scene/main.wren:Main\"\n";
    auto open = [&](const std::filesystem::path& input) { return musa::game::open_content(input); };

    for (const bool deflate : {false, true}) {
        write_zip(dir / "foo" / "bar.zip", {{"zag/musa.toml", toml}, {"zag/scene/main.wren", "x"}, {"zig/musa.toml", toml}}, deflate);
        write_file(dir / "pick.txt", "\xEF\xBB\xBF# comment\r\nfoo/bar.zip\r\n\r\nzag\\musa.toml\r\n");
        std::filesystem::path entry;
        {
            auto picked = open(dir / "pick.txt");
            check(picked.has_value(), "txt picks a game inside a zip");
            if (picked) {
                entry = picked->entry();
                check(entry.parent_path().filename() == "zag" && musa::read_text(entry) == toml && musa::read_text(entry.parent_path() / "scene" / "main.wren") == "x", "zip entries are readable next to the chosen musa.toml");
            }
        }
        check(!entry.empty() && !std::filesystem::exists(entry) && !musa::file_exists(entry), "nothing is unpacked and the mount ends on close");
    }

    write_file(dir / "folder.txt", "foo/bar.zip\nzig\n");
    check(open(dir / "folder.txt").has_value(), "a folder inside the zip is searched for musa.toml");
    auto ambiguous = open(dir / "foo" / "bar.zip");
    check(!ambiguous && ambiguous.error().find("zag/musa.toml zig/musa.toml") != std::string::npos, "zip with two games lists them");

    write_zip(dir / "one.zip", {{"musa.toml", toml}}, false);
    {
        auto single = open(dir / "one.zip");
        check(single && single->entry().parent_path().filename() == "one", "zip alone finds musa.toml, game folder named after the zip");
    }

    write_zip(dir / "outer.zip", {{"deep/one.zip", read_text(dir / "one.zip")}}, false);
    write_file(dir / "nested.txt", "outer.zip\ndeep/one.zip\n");
    check(open(dir / "nested.txt").has_value(), "zip inside zip");
    write_zip(dir / "outer-deflated.zip", {{"deep/one.zip", read_text(dir / "one.zip")}}, true);
    write_file(dir / "nested-deflated.txt", "outer-deflated.zip\ndeep/one.zip\n");
    {
        auto nested = open(dir / "nested-deflated.txt");
        check(nested && musa::read_text(nested->entry()) == toml, "deflated zip inside zip");
    }

    write_zip(dir / "evil.zip", {{"../evil.txt", "x"}}, false);
    check(!open(dir / "evil.zip") && !std::filesystem::exists(dir / "evil.txt"), "zip entries cannot escape");
    write_zip(dir / "rooted.zip", {{"/tmp/musa.toml", toml}}, false);
    check(!musa::assets::ZipArchive::load(dir / "rooted.zip"), "zip entries cannot be absolute");
    write_file(dir / "escape.txt", "one.zip\n../../../musa.toml\n");
    check(!open(dir / "escape.txt"), "txt cannot leave the zip");
    write_file(dir / "plain.txt", "foo/missing.toml\n");
    check(!open(dir / "plain.txt"), "missing path fails");
}

std::string sample_text(std::size_t size) {
    std::string text;
    text.reserve(size);
    musa::math::Random random{5};
    while (text.size() < size) text += "line " + std::to_string(random.next() % 1000) + "\n";
    text.resize(size);
    return text;
}

std::string read_chunk(musa::Stream& stream, std::size_t size) {
    std::string out(size, '\0');
    const auto read = stream.read({reinterpret_cast<std::uint8_t*>(out.data()), out.size()});
    out.resize(read ? *read : 0);
    return out;
}

void archive_tests() {
    const std::filesystem::path dir = std::filesystem::temp_directory_path() / "musa_archive";
    std::filesystem::remove_all(dir);
    std::filesystem::create_directories(dir);
    const std::string big = sample_text(300000);
    const std::filesystem::path path = dir / "a.zip";

    for (const bool deflate : {false, true}) {
        write_zip(path, {{"data/big.txt", big}, {"empty", ""}}, deflate);
        auto archive = musa::assets::ZipArchive::load(path);
        check(archive.has_value(), deflate ? "deflate zip opens" : "stored zip opens");
        if (!archive) continue;
        const auto whole = (*archive)->read("data/big.txt");
        const auto empty = (*archive)->read("empty");
        check(whole && std::string{whole->begin(), whole->end()} == big && empty && empty->empty(), "whole entries read back");
        auto stream = (*archive)->open("data/big.txt");
        check(stream.has_value() && (*stream)->size() == big.size(), "entry stream knows its size");
        if (!stream) continue;
        std::string joined;
        while (true) {
            const std::string chunk = read_chunk(**stream, 777);
            if (chunk.empty()) break;
            joined += chunk;
        }
        check(joined == big, "entry streams in chunks");
        const bool forward = (*stream)->seek(1000).has_value() && read_chunk(**stream, 50) == big.substr(1000, 50);
        const bool ahead = (*stream)->seek(250000).has_value() && read_chunk(**stream, 50) == big.substr(250000, 50);
        const bool back = (*stream)->seek(3).has_value() && read_chunk(**stream, 50) == big.substr(3, 50);
        check(forward && ahead && back && (*stream)->tell() == 53 && !(*stream)->seek(big.size() + 1), "entry stream seeks both ways");
        check(!(*archive)->read("missing") && !(*archive)->open("missing"), "missing entry fails");

        musa::mount(dir / "a", *archive);
        const auto listed = musa::DirSource{dir / "a"}.list({}, ".txt");
        const auto file = musa::open_file(dir / "a" / "data" / "big.txt");
        check(listed.size() == 1 && listed.front() == "data/big.txt" && file && musa::directory_exists(dir / "a" / "data") && !musa::file_exists(dir / "a" / "data"), "mounted zip lists and opens like a folder");
        musa::unmount(archive->get());
    }

    write_zip(path, {{"file", "hello world"}}, false);
    const std::string stored = read_text(path);
    write_zip(path, {{"file", big}}, true);
    const std::string deflated = read_text(path);
    auto reads = [&](const std::string& bytes, const char* name) {
        write_file(path, bytes);
        auto archive = musa::assets::ZipArchive::load(path);
        return archive && (*archive)->read(name).has_value();
    };
    auto patched = [](std::string bytes, std::size_t at, std::uint32_t value, int count) {
        std::string patch;
        put_le(patch, value, count);
        bytes.replace(at, patch.size(), patch);
        return bytes;
    };
    const std::size_t central = stored.find("PK\x01\x02");
    const std::size_t deflated_central = deflated.find("PK\x01\x02");
    check(reads(stored, "file") && reads(deflated, "file"), "untouched zips read");
    check(!reads(patched(stored, 34, 'j', 1), "file"), "flipped stored byte fails the checksum");
    check(!reads(patched(deflated, 34, 0xffffffffu, 4), "file"), "broken deflate data fails");
    check(!reads(patched(deflated, deflated_central + 24, 400000, 4), "file"), "deflate shorter than declared fails");
    check(!reads(patched(stored, central, 0, 4), "file"), "broken central signature fails");
    check(!reads(patched(stored, 0, 0, 4), "file"), "broken local header fails");
    check(!reads(patched(stored, central + 10, 12, 2), "file"), "unknown compression fails");
    check(!reads(patched(stored, central + 20, 1000, 4), "file"), "entry past the data fails");
    check(!reads(patched(stored, central + 42, 0x7fffffff, 4), "file"), "entry offset outside the file fails");
    check(!reads(patched(stored, stored.size() - 6, 0x7fffffff, 4), "file"), "directory outside the file fails");
    check(!reads(stored.substr(0, stored.size() - 10), "file") && !reads("PK", "file"), "truncated zip fails");
    write_zip(path, {{"bomb", std::string(4u << 20, '\0')}}, true);
    check(!musa::assets::ZipArchive::load(path), "entries expanding too far are refused");

    std::string buffer;
    for (const float value : {0.0f, 0.0f, 0.0f, 1.0f, 0.0f, 0.0f, 0.0f, 1.0f, 0.0f}) buffer.append(reinterpret_cast<const char*>(&value), sizeof value);
    buffer.append({'\0', '\0', '\1', '\0', '\2', '\0'});
    const std::string gltf = R"({"asset":{"version":"2.0"},"buffers":[{"uri":"tri.bin","byteLength":42}],"bufferViews":[{"buffer":0,"byteLength":36},{"buffer":0,"byteOffset":36,"byteLength":6}],"accessors":[{"bufferView":0,"componentType":5126,"count":3,"type":"VEC3","min":[0,0,0],"max":[1,1,0]},{"bufferView":1,"componentType":5123,"count":3,"type":"SCALAR"}],"meshes":[{"primitives":[{"attributes":{"POSITION":0},"indices":1}]}],"nodes":[{"mesh":0}]})";
    write_zip(path, {{"models/tri.gltf", gltf}, {"models/tri.bin", buffer}}, true);
    if (auto archive = musa::assets::ZipArchive::load(path)) {
        musa::mount(dir / "a", *archive);
        const auto model = musa::assets::load_model(dir / "a" / "models" / "tri.gltf", {});
        if (!model) std::printf("     %s\n", model.error().c_str());
        check(model && model->mesh.indices.size() == 3, "glTF with an external buffer loads from a zip");
        musa::unmount(archive->get());
    }

    FakeSession session;
    for (const auto& game : std::filesystem::directory_iterator{MUSA_GAMES_DIR}) {
        std::vector<std::pair<std::string, std::string>> files;
        for (const auto& file : std::filesystem::recursive_directory_iterator{game.path()}) {
            if (file.is_regular_file()) files.emplace_back(std::filesystem::relative(file.path(), game.path()).generic_string(), read_text(file.path()));
        }
        auto play = [&](const std::filesystem::path& input) {
            std::vector<std::uint8_t> state;
            const auto content = musa::game::open_content(input);
            if (!content) return state;
            const auto manifest = musa::game::load_manifest(content->entry());
            if (!manifest) return state;
            auto runtime = musa::game::Runtime::open(manifest->root, manifest->script, session, [](std::string_view) {}, {.workers = 2, .scene_module = manifest->scene_module, .scene_class = manifest->scene_class, .capacity = manifest->capacity, .soundfont = manifest->soundfont, .wren_memory = manifest->wren_memory, .core_options = manifest->core_options});
            if (!runtime) return state;
            for (int frame = 0; frame < 240; ++frame) {
                (*runtime)->update(scripted_input(frame));
                (*runtime)->draw();
            }
            state.resize((*runtime)->state_size());
            if ((*runtime)->faulted() || !(*runtime)->save(state)) state.clear();
            return state;
        };
        const auto plain = play(game.path() / "musa.toml");
        bool same = !plain.empty();
        for (const bool deflate : {false, true}) {
            write_zip(path, files, deflate);
            same = same && play(path) == plain;
        }
        check(same, ("zipped game plays like the folder: " + game.path().filename().string()).c_str());
    }
}

bool strips_cover(const std::vector<std::uint16_t>& indices, const musa::assets::Strips& strips) {
    std::size_t vertex = 0, triangle = 0;
    for (const std::uint16_t length : strips.lengths) {
        if (!length || vertex + length + 2 > strips.indices.size() || (triangle + length) * 3 > indices.size()) return false;
        for (std::size_t i = 0; i < length; ++i, ++triangle) {
            std::array<std::uint16_t, 3> got{strips.indices[vertex + i], strips.indices[vertex + i + 1], strips.indices[vertex + i + 2]};
            std::array<std::uint16_t, 3> want{indices[triangle * 3], indices[triangle * 3 + 1], indices[triangle * 3 + 2]};
            std::sort(got.begin(), got.end());
            std::sort(want.begin(), want.end());
            if (got != want) return false;
        }
        vertex += length + 2;
    }
    return vertex == strips.indices.size() && triangle == indices.size() / 3;
}

void strip_tests() {
    using namespace musa::assets;
    Strips strips;
    const std::vector<std::uint16_t> quad{0, 1, 2, 0, 2, 3};
    stripify(quad, strips);
    check(strips_cover(quad, strips) && strips.indices.size() == 4, "a quad becomes a strip of 4 vertices");

    const MeshData sphere = *build_sphere(8, 12, 1.0f, {1, 1, 1, 1});
    const auto welded = welded_indices(sphere);
    stripify(welded, strips);
    check(strips_cover(welded, strips) && strips.indices.size() < welded.size() * 2 / 3, "sphere strips cover the same triangles in order");
    bool identical = welded.size() == sphere.indices.size();
    for (std::size_t i = 0; identical && i < welded.size(); ++i) identical = std::memcmp(&sphere.vertices[welded[i]], &sphere.vertices[sphere.indices[i]], sizeof(Vertex)) == 0;
    check(identical, "welding only joins identical vertices");

    const MeshData faceted = flatten(*build_cube({1, 1, 1}, {1, 1, 1, 1}));
    const auto joined = welded_indices(faceted);
    stripify(joined, strips);
    check(strips_cover(joined, strips) && strips.indices.size() == 24, "a faceted cube welds back into one strip per face");

    musa::math::Random random{7};
    bool covered = true;
    for (int round = 0; round < 200; ++round) {
        std::vector<std::uint16_t> soup((round % 40) * 3);
        for (auto& index : soup) index = static_cast<std::uint16_t>(random.next() % 7);
        stripify(soup, strips);
        covered &= strips_cover(soup, strips);
    }
    check(covered, "random and degenerate triangle lists keep every triangle");
}

void spaceshipper_flow_tests() {
    FakeSession session;
    const std::filesystem::path dir = std::filesystem::temp_directory_path() / "musa_spaceshipper_flow";
    std::filesystem::remove_all(dir);
    std::filesystem::copy(std::string{MUSA_GAMES_DIR} + "/spaceshipper", dir, std::filesystem::copy_options::recursive);
    replace_once(dir / "scene" / "title.wren", "  update(dt) {\n", "  setup() {\n    super.setup()\n    if (Game.shared[\"seeded\"] == null) {\n      Game.shared[\"seeded\"] = true\n      progress.earn(5000, 1)\n    }\n    Engine.log(\"title credits=%(progress.credits)\")\n  }\n\n  update(dt) {\n");
    replace_once(dir / "scene" / "hangar.wren", "    _row = state[2]\n", "    _row = state[2]\n    Engine.log(\"hangar loaded tab=%(_tab) credits=%(progress.credits)\")\n");
    const auto manifest = musa::game::load_manifest(dir / "musa.toml");
    check(manifest.has_value(), "spaceshipper flow copy loads");
    if (!manifest) return;
    std::vector<std::string> logs;
    auto open = [&] {
        return musa::game::Runtime::open(manifest->root, manifest->script, session, [&](std::string_view line) { logs.emplace_back(line); }, {.workers = 0, .scene_module = manifest->scene_module, .scene_class = manifest->scene_class, .capacity = manifest->capacity});
    };
    auto game = open();
    check(game.has_value(), "spaceshipper flow opens");
    if (!game) return;
    musa::game::Runtime& runtime = **game;
    auto tap = [&](unsigned button) {
        musa::InputFrame input;
        input.pads[0].buttons = static_cast<std::uint16_t>(1u << button);
        runtime.update(input);
        runtime.draw();
        for (int i = 0; i < 2; ++i) {
            runtime.update({});
            runtime.draw();
        }
    };
    constexpr unsigned kB = 0, kStart = 3, kDown = 5, kRight = 7, kA = 8;
    for (int i = 0; i < 10; ++i) {
        runtime.update({});
        runtime.draw();
    }
    check(active_scene(runtime) == "scene/title.wren:TitleScene" && has_log(logs, "title credits=525"), "flow starts at the title with credits");
    int loudest = 0;
    std::vector<std::int16_t> heard(735 * 2);
    for (int i = 0; i < 180; ++i) {
        runtime.update({});
        runtime.draw();
        runtime.render_audio(heard);
        for (const auto sample : heard) loudest = std::max(loudest, std::abs(static_cast<int>(sample)));
    }
    check(loudest > 300 && !runtime.faulted(), "the title music is audible");
    std::printf("     title music peak %d\n", loudest);

    const std::string title = "scene/title.wren:TitleScene";
    const std::string hangar = "scene/hangar.wren:HangarScene";
    const std::string gameplay = "scene/gameplay.wren:GameplayScene";
    const std::string gameover = "scene/gameover.wren:GameOverScene";
    auto frames_of = [&](int count, std::uint16_t buttons) {
        musa::InputFrame input;
        input.pads[0].buttons = buttons;
        for (int i = 0; i < count; ++i) {
            runtime.update(input);
            runtime.draw();
        }
    };

    tap(kStart);
    check(active_scene(runtime) == hangar, "start at the title opens the hangar");
    for (int i = 0; i < 6; ++i) tap(kRight);
    tap(kDown);
    tap(kA);
    tap(kRight);
    tap(kDown);
    tap(kA);
    check(active_scene(runtime) == hangar && !runtime.faulted(), "hangar buys upgrades and parts");
    tap(kB);
    check(active_scene(runtime) == title, "b in the hangar returns to the title");
    tap(kA);
    check(active_scene(runtime) == gameplay, "title starts gameplay");
    frames_of(150, (1u << kA) | (1u << kB));
    frames_of(150, 0);
    check(active_scene(runtime) == gameplay && !runtime.faulted(), "gameplay fires and boosts for five seconds");
    tap(kStart);
    tap(kStart);
    check(active_scene(runtime) == gameplay, "start pauses and resumes");
    int frames = 0;
    while (active_scene(runtime) != gameover && frames < 40000 && !runtime.faulted()) {
        runtime.update({});
        runtime.draw();
        ++frames;
    }
    check(active_scene(runtime) == gameover && !runtime.faulted(), "the unattended ship dies and gameplay hands over to game over");
    frames_of(90, 0);
    tap(kStart);
    check(active_scene(runtime) == hangar, "start at game over goes to the hangar");
    tap(kB);
    check(active_scene(runtime) == title && !runtime.faulted(), "hangar back reaches the title again");
    std::string last_title;
    for (const auto& line : logs) if (line.rfind("title credits=", 0) == 0) last_title = line;
    const std::string credits = last_title.empty() ? "" : last_title.substr(std::string{"title credits="}.size());
    check(!credits.empty() && std::stoi(credits) > 0, "credits survive the scene changes");

    logs.clear();
    tap(kStart);
    tap(kRight);
    tap(kRight);
    check(active_scene(runtime) == hangar && !runtime.faulted(), "hangar reaches tab 2");
    std::vector<std::uint8_t> state(runtime.state_size());
    check(runtime.save(state).has_value(), "hangar state saves");
    auto other = open();
    check(other.has_value(), "second runtime opens");
    if (!other) return;
    logs.clear();
    check((*other)->load(state).has_value(), "second runtime loads the hangar state");
    check(has_log(logs, "hangar loaded tab=2 credits=" + credits), "loaded hangar keeps tab 2");
    check(active_scene(**other) == hangar, "loaded runtime is in the hangar");
    for (int i = 0; i < 30; ++i) {
        (*other)->update({});
        (*other)->draw();
    }
    check(!(*other)->faulted(), "loaded hangar keeps running");
    std::filesystem::remove_all(dir);
}

int main() {
    math_tests();
    loader_tests();
    procedural_tests();
    strip_tests();
    lobby_tests();
    mouse_tests();
    i18n_tests();
    text_tests();
    text_effect_tests();
    runtime_tests();
    scene_tests();
    transition_tests();
    physics_tests();
    spaceshipper_flow_tests();
    content_tests();
    archive_tests();
    audio_tests();
    std::printf(failures ? "%d FAILED\n" : "all passed\n", failures);
    return failures ? 1 : 0;
}
