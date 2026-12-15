#include "musa-engine/script/vm.hpp"

namespace musa::script {

std::string_view prelude_source() {
    return R"wren(
class Math {
  foreign static sin(x)
  foreign static cos(x)
  static pi { 3.141592653589793 }
  static tau { 6.283185307179586 }
  static abs(x) { x < 0 ? -x : x }
  static min(a, b) { a < b ? a : b }
  static max(a, b) { a > b ? a : b }
  static clamp(x, lo, hi) { x < lo ? lo : (x > hi ? hi : x) }
  static lerp(a, b, t) { a + (b - a) * t }
  static radians(degrees) { degrees * 0.017453292519943295 }
  static sqrt(x) { x.sqrt }
}

foreign class Vec2 {
  construct new(x, y) {}
  foreign x
  foreign y
  foreign x=(value)
  foreign y=(value)
  foreign +(other)
  foreign -(other)
  foreign *(other)
  foreign /(scalar)
  foreign -
  foreign dot(other)
  foreign length
  foreign lengthSquared
  foreign normalized
  foreign lerp(other, t)
  foreign toString
  static zero { Vec2.new(0, 0) }
}

foreign class Vec3 {
  construct new(x, y, z) {}
  foreign x
  foreign y
  foreign z
  foreign x=(value)
  foreign y=(value)
  foreign z=(value)
  foreign +(other)
  foreign -(other)
  foreign *(other)
  foreign /(scalar)
  foreign -
  foreign dot(other)
  foreign cross(other)
  foreign length
  foreign lengthSquared
  foreign normalized
  foreign lerp(other, t)
  foreign toString
  static zero { Vec3.new(0, 0, 0) }
  static one { Vec3.new(1, 1, 1) }
  static up { Vec3.new(0, 1, 0) }
  static forward { Vec3.new(0, 0, 1) }
}

foreign class Vec4 {
  construct new(x, y, z, w) {}
  foreign x
  foreign y
  foreign z
  foreign w
  foreign x=(value)
  foreign y=(value)
  foreign z=(value)
  foreign w=(value)
  foreign +(other)
  foreign -(other)
  foreign *(other)
  foreign /(scalar)
  foreign -
  foreign dot(other)
  foreign length
  foreign lengthSquared
  foreign normalized
  foreign lerp(other, t)
  foreign toString
  static zero { Vec4.new(0, 0, 0, 0) }
  static white { Vec4.new(1, 1, 1, 1) }
}

class Random {
  foreign static seed(value)
  foreign static unit
  foreign static hash(a, b)
  foreign static range(low, high)
  foreign static integer(low, high)
  foreign static state
  foreign static state=(value)
}

class Engine {
  foreign static log(message)
}

class Button {
  static b { 0 }
  static y { 1 }
  static select { 2 }
  static start { 3 }
  static up { 4 }
  static down { 5 }
  static left { 6 }
  static right { 7 }
  static a { 8 }
  static x { 9 }
  static l { 10 }
  static r { 11 }
  static l2 { 12 }
  static r2 { 13 }
}

class Axis {
  static leftX { 0 }
  static leftY { 1 }
  static rightX { 2 }
  static rightY { 3 }
}

class Input {
  foreign static held(player, button)
  foreign static pressed(player, button)
  foreign static released(player, button)
  foreign static axis(player, axis)
}

class Multiplayer {
  foreign static playerId
  foreign static playerCount
  foreign static isHost
  foreign static state_
  foreign static listing_
  foreign static roomCount_
  foreign static room_(index)
  foreign static refresh()
  foreign static createRoom(name, capacity)
  foreign static joinRoom(index)
  foreign static leave()
  static state { ["offline", "browsing", "hosting", "joining", "connected"][state_] }
  static online { state_ == 4 }
  static loading { listing_ == 1 }
  static rooms {
    var list = []
    for (i in 0...roomCount_) {
      var r = room_(i)
      list.add({"name": r[0], "region": r[1], "players": r[2], "capacity": r[3], "joinable": r[4]})
    }
    return list
  }
}

class PixelFormat {
  static rgb565 { 0 }
  static rgba5551 { 1 }
  static rgba8888 { 2 }
}

class Texture {
  construct new_(id) { _id = id }
  id { _id }
  foreign static checker_(size, cell, a, b, format)
  foreign static noise_(size, seed, base, variation, format)
  foreign static load_(path, format)
  static checker(size, cell, a, b) { Texture.new_(checker_(size, cell, a, b, PixelFormat.rgb565)) }
  static checker(size, cell, a, b, format) { Texture.new_(checker_(size, cell, a, b, format)) }
  static noise(size, seed, base, variation) { Texture.new_(noise_(size, seed, base, variation, PixelFormat.rgb565)) }
  static noise(size, seed, base, variation, format) { Texture.new_(noise_(size, seed, base, variation, format)) }
  static load(path) { Texture.new_(load_(path, PixelFormat.rgb565)) }
  static load(path, format) { Texture.new_(load_(path, format)) }
}

class Model {
  construct new_(mesh, texture) {
    _mesh = mesh
    _texture = texture
    _tint = Vec4.white
    _shader = null
  }
  mesh { _mesh }
  texture { _texture }
  texture=(value) { _texture = value }
  tint { _tint }
  tint=(value) { _tint = value }
  shader { _shader }
  shader=(value) { _shader = value }
  foreign static tuft_(blades, area, width, height, seed, base, tip)
  foreign static rock_(rings, segments, radius, roughness, seed, color)
  static meadow(blades, area, width, height, seed, base, tip) { Model.new_(tuft_(blades, area, width, height, seed, base, tip), null) }
  static rock(radius, roughness, seed, color) { Model.new_(rock_(5, 8, radius, roughness, seed, color), null) }
  foreign static cube_(half, color)
  foreign static grid_(columns, rows, width, depth, amplitude, seed, color, uvRepeat)
  foreign static sphere_(rings, segments, radius, color)
  foreign static mesh_(positions, indices, color)
  foreign static load_(path, node, height, format)
  static cube(half) { Model.new_(cube_(half, Vec4.white), null) }
  static cube(half, color) { Model.new_(cube_(half, color), null) }
  static grid(columns, rows, width, depth, amplitude, seed, color, uvRepeat) {
    return Model.new_(grid_(columns, rows, width, depth, amplitude, seed, color, uvRepeat), null)
  }
  static sphere(rings, segments, radius, color) { Model.new_(sphere_(rings, segments, radius, color), null) }
  static mesh(positions, indices, color) { Model.new_(mesh_(positions, indices, color), null) }
  static load(path) { load(path, "", 0, PixelFormat.rgb565) }
  static load(path, node, height) { load(path, node, height, PixelFormat.rgb565) }
  static load(path, node, height, format) {
    var loaded = load_(path, node, height, format)
    return Model.new_(loaded[0], loaded[1] == 0 ? null : Texture.new_(loaded[1]))
  }
}

class Hit {
  construct new_(values) { _values = values }
  push { Vec3.new(_values[0], _values[1], _values[2]) }
  depth { _values[3] }
  position { Vec3.new(_values[4], _values[5], _values[6]) }
  kind { _values[7] }
  layer { _layer }
  layer=(value) { _layer = value }
}

class Scatter {
  construct new(seed) {
    _id = Scatter.create_(seed)
    _cell = 10
    _density = 0.5
    _perCell = 1
    _layer = 0
    _bands = 5
    _tightness = 0.85
    _altLow = 0
    _altHigh = 0
    Scatter.all_.add(this)
  }
  static all_ { __all == null ? (__all = []) : __all }
  foreign static create_(seed)
  foreign static configure_(id, cell, density, perCell, layer, bands, tightness, altLow, altHigh)
  foreign static add_(id, mesh, texture, weight, minScale, maxScale)
  foreign static clearing_(id, center, radius)
  foreign static draw_(id, range, coneCosine)
  foreign static hit_(id, position, radius)

  sync_() { Scatter.configure_(_id, _cell, _density, _perCell, _layer, _bands, _tightness, _altLow, _altHigh) }
  cell=(value) {
    _cell = value
    sync_()
  }
  density=(value) {
    _density = value
    sync_()
  }
  perCell=(value) {
    _perCell = value
    sync_()
  }
  layer=(mask) {
    _layer = mask
    sync_()
  }
  layer { _layer }
  bands=(value) {
    _bands = value
    sync_()
  }
  tightness=(value) {
    _tightness = value
    sync_()
  }
  altitude(low, high) {
    _altLow = low
    _altHigh = high
    sync_()
  }
  add(model, weight, minScale, maxScale) { Scatter.add_(_id, model.mesh, model.texture == null ? 0 : model.texture.id, weight, minScale, maxScale) }
  add(model) { add(model, 1, 1, 1) }
  clearing(center, radius) { Scatter.clearing_(_id, center, radius) }
  draw(range) { Scatter.draw_(_id, range, 0.5) }
  draw(range, coneCosine) { Scatter.draw_(_id, range, coneCosine) }
  hit(position, radius) {
    var values = Scatter.hit_(_id, position, radius)
    if (values == null) return null
    var hit = Hit.new_(values)
    hit.layer = _layer
    return hit
  }
}

class Collision {
  static hit(position, radius, mask) {
    var best = null
    for (scatter in Scatter.all_) {
      if (scatter.layer == 0 || (scatter.layer & mask) == 0) continue
      var hit = scatter.hit(position, radius)
      if (hit != null && (best == null || hit.depth > best.depth)) best = hit
    }
    return best
  }
}

class Layer {
  static none { 0 }
  static a { 1 }
  static b { 2 }
  static c { 4 }
  static d { 8 }
  static e { 16 }
  static f { 32 }
  static g { 64 }
  static h { 128 }
  static all { 0xffffff }
}

class Actor {
  construct new() {
    _position = Vec3.zero
    _rotation = Vec3.zero
    _scale = Vec3.one
  }
  position { _position }
  position=(value) { _position = value }
  rotation { _rotation }
  rotation=(value) { _rotation = value }
  scale { _scale }
  scale=(value) { _scale = value }
}

class Shader {
  construct new_(id) { _id = id }
  id { _id }
  foreign static load_(path)
  foreign static set_(id, name, value)
  static load(path) { Shader.new_(load_(path)) }
  set(name, value) {
    Shader.set_(_id, name, value)
    return this
  }
}

class Options {
  static resolve(spec, given) {
    var out = []
    for (entry in spec) {
      var value = given.containsKey(entry[0]) ? given[entry[0]] : entry[1]
      out.addAll(flat_(value))
    }
    return out
  }
  static flat_(value) {
    if (value is Num) return [value]
    if (value is Bool) return [value ? 1 : 0]
    if (value is Vec4) return [value.x, value.y, value.z, value.w]
    return [value.x, value.y, value.z]
  }
}

class Wind {
  static spec_ { [
    ["seed", 1], ["x", 1], ["z", 0], ["speed", 6], ["gust", 3], ["gustScale", 0.02], ["gustRate", 0.6],
    ["vortexCell", 70], ["vortexDensity", 0.5], ["vortexMin", 6], ["vortexMax", 14], ["vortexStrength", 10], ["vortexHeight", 14]
  ] }
  construct new(options) { _id = Wind.create_(Options.resolve(Wind.spec_, options)) }
  construct new() { _id = Wind.create_(Options.resolve(Wind.spec_, {})) }
  foreign static create_(values)
  foreign static at_(id, position, time)
  id { _id }
  at(position, time) { Wind.at_(_id, position, time) }
}

class Particles {
  static spec_ { [
    ["count", 64], ["seed", 1], ["box", Vec3.new(100, 30, 100)], ["velocity", Vec3.zero], ["spread", Vec3.zero], ["color", Vec4.white],
    ["size", 0.2], ["sizeSpread", 0.4], ["stretch", 0], ["sway", 0], ["swayRate", 2], ["spin", 0], ["tumble", 0], ["grounded", false], ["ahead", 0.3],
    ["perVortex", 0], ["rise", 0.35], ["twist", 5], ["spinRate", 2.5], ["range", 120]
  ] }
  construct new(options) {
    _values = Options.resolve(Particles.spec_, options)
    _wind = options.containsKey("wind") ? options["wind"].id : -1
    _texture = options.containsKey("texture") ? options["texture"].id : 0
    _shader = options.containsKey("shader") ? options["shader"].id : 0
  }
  foreign static emit_(values, wind, time, texture, shader)
  draw(time) { Particles.emit_(_values, _wind, time, _texture, _shader) }
}

class Draw {
  foreign static model_(mesh, texture, position, rotation, scale, tint, shader)
  foreign static time_(seconds)
  foreign static wind_(velocity)
  foreign static clear_(color)
  foreign static light_(direction, color, ambient)
  foreign static fog_(color, start, end)
  foreign static camera_(eye, target, fovDegrees)
  static model(model, position, rotation, scale) {
    model_(model.mesh, model.texture == null ? 0 : model.texture.id, position, rotation, scale, model.tint, model.shader == null ? 0 : model.shader.id)
  }
  static model(model, position) { Draw.model(model, position, Vec3.zero, Vec3.one) }
  static actor(model, actor) { Draw.model(model, actor.position, actor.rotation, actor.scale) }
  static clear(color) { clear_(color) }
  static wind(velocity) { wind_(velocity) }
  static light(direction, color, ambient) { light_(direction, color, ambient) }
  static fog(color, start, end) { fog_(color, start, end) }
}

class Camera {
  static init_() {
    __eye = Vec3.new(0, 3, -8)
    __look = Vec3.zero
    __fov = 60
    __target = null
    __offset = Vec3.new(0, 2.5, -7)
    __smoothing = 6
  }
  static fov { __fov }
  static fov=(degrees) { __fov = degrees }
  static offset=(value) { __offset = value }
  static smoothing=(value) { __smoothing = value }
  static position { __eye }
  static position=(value) { __eye = value }
  static lookAt(point) { __look = point }
  static setTarget(target) { setTarget(target, __offset) }
  static setTarget(target, offset) {
    __target = target
    __offset = offset
    __eye = desired_()
    __look = target.position
  }
  static clearTarget() { __target = null }
  static desired_() {
    var a = __target.rotation.y
    var c = Math.cos(a)
    var s = Math.sin(a)
    var o = __offset
    return __target.position + Vec3.new(o.x * c + o.z * s, o.y, o.z * c - o.x * s)
  }
  static update_(dt) {
    if (__target == null) return
    var t = Math.min(1, __smoothing * dt)
    __eye = __eye.lerp(desired_(), t)
    __look = __look.lerp(__target.position, t)
  }
  static apply_() { Draw.camera_(__eye, __look, __fov) }
  static state { [__eye.x, __eye.y, __eye.z, __look.x, __look.y, __look.z, __fov] }
  static state=(s) {
    __eye = Vec3.new(s[0], s[1], s[2])
    __look = Vec3.new(s[3], s[4], s[5])
    __fov = s[6]
  }
}

class Game {
  construct new() {}
  update(dt) {}
  draw() {}
  save() { [] }
  load(state) {}
  static capacity=(bytes) { __capacity = bytes }
  static run(game) {
    __game = game
  }
  static ready_ { __game != null }
  static capacity_ { __capacity == null ? 16384 : __capacity }
  static time { __time == null ? 0 : __time }
  static update_(dt) {
    __time = Game.time + dt
    __game.update(dt)
    Camera.update_(dt)
  }
  static draw_() {
    Camera.apply_()
    Draw.time_(Game.time)
    __game.draw()
  }
  static save_() { [__game.save(), Camera.state, Game.time] }
  static load_(state) {
    __game.load(state[0])
    Camera.state = state[1]
    __time = state[2]
  }
}

Camera.init_()
)wren";
}

}
