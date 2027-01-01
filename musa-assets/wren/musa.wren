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
  static setSeed(value) { Random.seed(value) }
  static random() { Random.unit }
  static random(value) { value is Map ? Rng.new(value) : random(0, value) }
  static random(a, b) { Random.integer(min(a, b).floor, max(a, b).floor) }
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

class Engine {
  foreign static log(message)
  foreign static quit()
  foreign static moduleDone_(name)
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

class MouseButton {
  static left { 0 }
  static right { 1 }
}

class Input {
  foreign static held(player, button)
  foreign static pressed(player, button)
  foreign static released(player, button)
  foreign static axis(player, axis)
  foreign static mouseX
  foreign static mouseY
  foreign static mouseMoved
  foreign static mouseWheel
  foreign static mouseHeld(button)
  foreign static mousePressed(button)
  foreign static mouseReleased(button)
  static mouse { Vec2.new(mouseX, mouseY) }
  static mouseOver(x, y, width, height) { mouseX >= x && mouseY >= y && mouseX < x + width && mouseY < y + height }
}

class I18n {
  foreign static load(folder)
  foreign static translate_(msgid)
  foreign static language
  foreign static language=(code)
  foreign static systemLanguage
  foreign static languages
  foreign static name(code)
  static t(msgid) { translate_(msgid) }
  static t(msgid, args) {
    var text = translate_(msgid)
    for (i in 0...args.count) text = text.replace("{%(i)}", args[i].toString)
    return text
  }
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
  foreign static send(text)
  foreign static receive()
  foreign static peers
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
  foreign static pixels_(width, height, colors)
  static pixels(width, height, colors) { Texture.new_(pixels_(width, height, colors)) }
  static load(path) { Texture.new_(load_(path, PixelFormat.rgb565)) }
  static load(path, format) { Texture.new_(load_(path, format)) }
}

class Model {
  construct new_(mesh, texture) {
    _mesh = mesh
    _texture = texture
    _tint = Vec4.white
    _shader = null
    _lods = true
    _specular = 0
    _matcap = null
  }
  lods { _lods }
  lods=(value) { _lods = value }
  mesh { _mesh }
  texture { _texture }
  texture=(value) { _texture = value }
  tint { _tint }
  tint=(value) { _tint = value }
  shader { _shader }
  shader=(value) { _shader = value }
  specular { _specular }
  specular=(value) { _specular = value }
  matcap { _matcap }
  matcap=(value) { _matcap = value }
  foreign static grass_(count, area, height, seed, base, tip)
  static grass(count, area, height, seed, base, tip) {
    var loaded = grass_(count, area, height, seed, base, tip)
    var model = Model.new_(loaded[0], Texture.new_(loaded[1]))
    model.shader = Shader.cutout
    model.lods = false
    return model
  }
  foreign static tuft_(blades, area, width, height, seed, base, tip)
  foreign static rock_(rings, segments, radius, roughness, seed, color)
  static meadow(blades, area, width, height, seed, base, tip) { Model.new_(tuft_(blades, area, width, height, seed, base, tip), null) }
  static rock(radius, roughness, seed, color) { Model.new_(rock_(5, 8, radius, roughness, seed, color), null) }
  foreign static cube_(half, color)
  foreign static voxels_(nx, ny, nz, cell, cells, palette, shade)
  foreign static release_(mesh)
  foreign static grid_(columns, rows, width, depth, amplitude, seed, color, uvRepeat)
  foreign static sphere_(rings, segments, radius, color)
  foreign static mesh_(positions, indices, color)
  foreign static load_(path, node, height, format)
  foreign static paint_(mesh, color, leaves)
  foreign static facet_(mesh)
  foreign static shade_(mesh, floor)
  paintBrown(color) { Model.paint_(_mesh, color, 0) }
  paintLeaves(color) { Model.paint_(_mesh, color, 1) }
  facet() { Model.facet_(_mesh) }
  shade(floor) { Model.shade_(_mesh, floor) }
  static voxels(grid) { Model.new_(voxels_(grid.width, grid.height, grid.depth, grid.cell, grid.cells, grid.palette, grid.shade), null) }
  release() { Model.release_(_mesh) }
  static cube(half) { Model.new_(cube_(half, Vec4.white), null) }
  static cube(half, color) { Model.new_(cube_(half, color), null) }
  static grid(columns, rows, width, depth, amplitude, seed, color, uvRepeat) {
    return Model.new_(grid_(columns, rows, width, depth, amplitude, seed, color, uvRepeat), null)
  }
  static sphere(rings, segments, radius, color) { Model.new_(sphere_(rings, segments, radius, color), null) }
  static mesh(positions, indices, color) { Model.new_(mesh_(positions, indices, color), null) }
  foreign static mesh_(positions, indices, color, normals)
  foreign static mesh_(positions, indices, color, normals, uvs)
  static mesh(positions, indices, color, normals) { Model.new_(mesh_(positions, indices, color, normals), null) }
  static mesh(positions, indices, color, normals, uvs) { Model.new_(mesh_(positions, indices, color, normals, uvs), null) }
  static load(path) { load(path, "", 0, PixelFormat.rgb565) }
  static load(path, node, height) { load(path, node, height, PixelFormat.rgb565) }
  static load(path, node, height, format) {
    var loaded = load_(path, node, height, format)
    return Model.new_(loaded[0], loaded[1] == 0 ? null : Texture.new_(loaded[1]))
  }
}

class Voxels {
  construct new(width, height, depth, cell, palette) {
    _width = width
    _height = height
    _depth = depth
    _cell = cell
    _palette = palette
    _shade = 0.12
    _cells = List.filled(width * height * depth, 0)
    _model = null
    _dirty = true
  }
  width { _width }
  height { _height }
  depth { _depth }
  cell { _cell }
  palette { _palette }
  shade { _shade }
  shade=(value) { _shade = value }
  cells { _cells }
  cells=(value) {
    _cells = value
    _dirty = true
  }
  count { _cells.count {|c| c != 0 } }
  inside(x, y, z) { x >= 0 && y >= 0 && z >= 0 && x < _width && y < _height && z < _depth }
  index_(x, y, z) { x + y * _width + z * _width * _height }
  get(x, y, z) { inside(x, y, z) ? _cells[index_(x, y, z)] : 0 }
  set(x, y, z, value) {
    if (!inside(x, y, z)) return
    _cells[index_(x, y, z)] = value
    _dirty = true
  }
  center(x, y, z) { Vec3.new((x + 0.5 - _width / 2) * _cell, (y + 0.5 - _height / 2) * _cell, (z + 0.5 - _depth / 2) * _cell) }
  carve(point, radius) {
    var removed = 0
    for (z in 0..._depth) for (y in 0..._height) for (x in 0..._width) {
      if (get(x, y, z) != 0 && (center(x, y, z) - point).length <= radius) {
        set(x, y, z, 0)
        removed = removed + 1
      }
    }
    return removed
  }
  model {
    if (_dirty) {
      if (_model != null) _model.release()
      _model = Model.voxels(this)
      _dirty = false
    }
    return _model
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
  static keys_ { ["cell", "density", "perCell", "layer", "bands", "tightness", "altLow", "altHigh", "lodNear", "lodFar", "impostor", "jitter", "spacing", "band", "tilt", "trunk", "core", "coreDensity", "flatBand", "flatCosine", "shadow", "shadowRange"] }
  construct new(seed) {
    _id = Scatter.create_(seed)
    _tail = null
    _o = {"cell": 10, "density": 0.5, "perCell": 1, "layer": 0, "bands": 5, "tightness": 0.85, "altLow": 0, "altHigh": 0, "lodNear": 0, "lodFar": 0,
      "impostor": 0, "jitter": 1, "spacing": 0, "band": 0, "tilt": 0, "trunk": 0, "core": 0, "coreDensity": 1, "flatBand": 0, "flatCosine": -2, "shadow": 0, "shadowRange": 0}
    Scatter.all_.add(this)
  }
  static all_ { __all == null ? (__all = []) : __all }
  foreign static create_(seed)
  foreign static configure_(id, values)
  foreign static add_(id, mesh, texture, weight, minScale, maxScale, shader, lods)
  foreign static addLater_(id, mesh, texture, weight, minScale, maxScale, shader, lods)
  foreign static clearing_(id, center, radius)
  foreign static draw_(id, range, coneCosine, inner)
  foreign static hit_(id, position, radius)

  set_(key, value) {
    _o[key] = value is Bool ? (value ? 1 : 0) : value
    Scatter.configure_(_id, Scatter.keys_.map {|k| _o[k] }.toList)
  }
  cell=(value) { set_("cell", value) }
  density=(value) { set_("density", value) }
  perCell=(value) { set_("perCell", value) }
  layer=(mask) { set_("layer", mask) }
  layer { _o["layer"] }
  bands=(value) { set_("bands", value) }
  tightness=(value) { set_("tightness", value) }
  impostors=(value) { set_("impostor", value) }
  band=(value) { set_("band", value) }
  spacing=(value) { set_("spacing", value) }
  jitter=(value) { set_("jitter", value) }
  tilt=(value) { set_("tilt", value) }
  trunk=(value) { set_("trunk", value) }
  flat(band, degrees) {
    _o["flatBand"] = band
    set_("flatCosine", Math.cos(degrees * 0.017453292519943295))
  }
  shadows(strength, range) {
    _o["shadow"] = strength
    set_("shadowRange", range)
  }
  thin(halfWidth, keep) {
    _o["core"] = halfWidth
    set_("coreDensity", keep)
  }
  altitude(low, high) {
    _o["altLow"] = low
    set_("altHigh", high)
  }
  lods(near, far) {
    _o["lodNear"] = near
    set_("lodFar", far)
  }
  add(model, weight, minScale, maxScale) {
    if (model is Task) {
      var previous = _tail
      _tail = Scheduler.add {
        if (previous != null) previous.wait()
        addLater(model.wait(), weight, minScale, maxScale)
      }
      return _tail
    }
    return Scatter.add_(_id, model.mesh, model.texture == null ? 0 : model.texture.id, weight, minScale, maxScale, model.shader == null ? 0 : model.shader.id, model.lods ? 1 : 0)
  }
  add(model) { add(model, 1, 1, 1) }
  addLater(model, weight, minScale, maxScale) { Scatter.addLater_(_id, model.mesh, model.texture == null ? 0 : model.texture.id, weight, minScale, maxScale, model.shader == null ? 0 : model.shader.id, model.lods ? 1 : 0) }
  clearing(center, radius) { Scatter.clearing_(_id, center, radius) }
  draw(range) { Scatter.draw_(_id, range, 0.5, 0) }
  draw(range, coneCosine) { Scatter.draw_(_id, range, coneCosine, 0) }
  draw(range, coneCosine, inner) { Scatter.draw_(_id, range, coneCosine, inner) }
  hit(position, radius) {
    var values = Scatter.hit_(_id, position, radius)
    if (values == null) return null
    var hit = Hit.new_(values)
    hit.layer = _o["layer"]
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

class Task {
  construct new_(body) {
    _done = false
    _failed = false
    _value = null
    _error = null
    _fiber = Fiber.new { _value = body.call() }
    Scheduler.created_()
  }
  ready { _done }
  failed { _failed }
  error { _error }
  value { _value }
  step_() {
    if (_done) return
    Scheduler.current_ = this
    _fiber.try()
    Scheduler.current_ = null
    if (!_fiber.isDone) return
    _done = true
    if (_fiber.error != null) {
      _failed = true
      _error = _fiber.error
      Engine.log("task failed: %(_error)")
    }
    Scheduler.finished_()
  }
  wait() {
    if (Scheduler.current_ == null) Fiber.abort("wait only works inside Scheduler.add")
    while (!_done) Fiber.yield()
    if (_failed) Fiber.abort(_error)
    return _value
  }
  then(fn) { Scheduler.add { fn.call(wait()) } }
}

class Scheduler {
  static tasks_ { __tasks == null ? (__tasks = []) : __tasks }
  static current_ { __current }
  static current_=(value) { __current = value }
  static created_() { __created = (__created == null ? 0 : __created) + 1 }
  static finished_() { __finished = (__finished == null ? 0 : __finished) + 1 }
  static add(body) {
    var task = Task.new_(body)
    tasks_.add(task)
    return task
  }
  static pump_() {
    var i = 0
    while (i < tasks_.count) {
      tasks_[i].step_()
      i = i + 1
    }
    __tasks = tasks_.where {|task| !task.ready }.toList
  }
  static idle { tasks_.count == 0 && Load.getProgressCount() == Load.getTotalCount() }
  static running { __current != null }
  static total { __created == null ? 0 : __created }
  static done { __finished == null ? 0 : __finished }
  static yield() { Fiber.yield() }
  static frames(count) {
    for (i in 0...count) Fiber.yield()
  }
  static sleep(seconds) {
    var until = Game.time + seconds
    while (Game.time < until) Fiber.yield()
  }
  static all(tasks) { tasks.map {|task| task.wait() }.toList }
  static finish() {
    var guard = 0
    while (!idle && guard < 100000) {
      Load.finish_()
      pump_()
      guard = guard + 1
    }
  }
}

class Load {
  foreign static model_(path, node, height, format)
  foreign static texture_(path, format)
  foreign static shader_(path)
  foreign static state_(kind, id)
  foreign static total_()
  foreign static done_()
  foreign static workers_()
  foreign static finish_()
  static wait(handle, kind, id, name) {
    if (!Scheduler.running) return handle
    while (state_(kind, id) == 0) Fiber.yield()
    if (state_(kind, id) == 2) Fiber.abort("load failed: %(name)")
    return handle
  }
  static model(path) { model(path, "", 0, PixelFormat.rgb565) }
  static model(path, node, height) { model(path, node, height, PixelFormat.rgb565) }
  static model(path, node, height, format) {
    var loaded = model_(path, node, height, format)
    var handle = Model.new_(loaded[0], Texture.new_(loaded[1]))
    return wait(handle, 0, loaded[0], path)
  }
  static texture(path) { texture(path, PixelFormat.rgb565) }
  static texture(path, format) {
    var id = texture_(path, format)
    return wait(Texture.new_(id), 1, id, path)
  }
  static shader(path) {
    var id = shader_(path)
    return wait(Shader.new_(id), 2, id, path)
  }
  static getTotalCount() { total_() }
  static getProgressCount() { done_() }
  static workers { workers_() }
  static progress {
    var total = total_() + Scheduler.total
    return total == 0 ? 1 : Math.min(1, (done_() + Scheduler.done) / total)
  }
  static finish() { Scheduler.finish() }
}

class Shader {
  construct new_(id) { _id = id }
  id { _id }
  foreign static load_(path)
  foreign static set_(id, name, value)
  static load(path) { Shader.new_(load_(path)) }
  static ground { Shader.new_(16776965) }
  static terrain { Shader.new_(16776964) }
  static cutout { Shader.new_(16776961) }
  static billboard { Shader.new_(16776962) }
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
  static merge(spec, given) {
    var out = {}
    for (entry in spec) out[entry[0]] = given.containsKey(entry[0]) ? given[entry[0]] : entry[1]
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

class Terrain {
  foreign static set_(amplitude, wavelength, seed, step)
  foreign static height_(x, z)
  static set(options) {
    var o = Options.merge([["amplitude", 0], ["wavelength", 120], ["seed", 1], ["step", 0]], options)
    set_(o["amplitude"], o["wavelength"], o["seed"], o["step"])
  }
  static height(x, z) { height_(x, z) }
}

class Grass {
  static spec_ { [
    ["seed", 13], ["cell", 16], ["clumps", 90], ["height", 1.1], ["range", 60], ["variants", 3],
    ["base", Vec4.new(0.2, 0.42, 0.13, 1)], ["tip", Vec4.new(0.58, 0.78, 0.28, 1)]
  ] }
  construct new(options) {
    var o = Options.merge(Grass.spec_, options)
    _range = o["range"]
    _scatter = Scatter.new(o["seed"])
    _scatter.cell = o["cell"]
    _scatter.density = 1
    _scatter.jitter = 0.3
    for (i in 0...o["variants"]) {
      _scatter.add(Model.grass(o["clumps"], o["cell"], o["height"], o["seed"] + i, o["base"], o["tip"]), 1, 1, 1)
    }
  }
  construct new() { Grass.new({}) }
  draw() { _scatter.draw(_range, 0.3) }
}

class Font {
  construct new_(id) { _id = id }
  id { _id }
  foreign static default_(size)
  foreign static load_(path, size)
  foreign static shadow_(id, dx, dy, color)
  foreign static width_(id, text)
  foreign static height_(id, text)
  foreign static lineHeight_(id)
  static default(size) { Font.new_(default_(size)) }
  static load(path, size) { Font.new_(load_(path, size)) }
  shadow(dx, dy, color) { Font.new_(Font.shadow_(_id, dx, dy, color)) }
  width(text) { Font.width_(_id, text.toString) }
  height(text) { Font.height_(_id, text.toString) }
  lineHeight { Font.lineHeight_(_id) }
}

class CoreOption {
  foreign static [name]
  foreign static [name]=(value)
}

class Musa {
  static coreOption { CoreOption }
  foreign static deviceName
  foreign static drawSplash()
  foreign static totalVmMemory
  foreign static usedVmMemory
  foreign static freeVmMemory
}

class Screen {
  foreign static width
  foreign static height
  foreign static high_
  foreign static high_=(value)
  static quality { high_ ? "high" : "low" }
  static quality=(value) {
    if (value != "low" && value != "high") Fiber.abort("quality must be \"low\" or \"high\"")
    high_ = value == "high"
  }
}

class Draw {
  foreign static text_(font, text, x, y, color)
  static text(text, x, y) { text_(Font.default_(16), text.toString, x, y, Vec4.white) }
  static text(font, text, x, y) { text_(font.id, text.toString, x, y, Vec4.white) }
  static text(font, text, x, y, color) { text_(font.id, text.toString, x, y, color) }
  foreign static model_(mesh, texture, position, rotation, scale, tint, shader, specular, matcap)
  foreign static hud_()
  foreign static vignette_(strength)
  foreign static bar_(fraction)
  static hud() { hud_() }
  static vignette(strength) { vignette_(strength) }
  static bar(fraction) { bar_(fraction) }
  foreign static time_(seconds)
  foreign static wind_(velocity)
  foreign static clear_(color)
  foreign static light_(direction, color, ambient)
  foreign static bounce_(color)
  foreign static shadowModel_(mesh, position, rotation, scale, strength)
  foreign static shadow_(position, radius, strength)
  foreign static shadow_(position, radius, strength, lift)
  foreign static fog_(color, start, end)
  foreign static camera_(eye, target, fovDegrees)
  static model(model, position, rotation, scale) {
    model_(model.mesh, model.texture == null ? 0 : model.texture.id, position, rotation, scale, model.tint, model.shader == null ? 0 : model.shader.id, model.specular, model.matcap == null ? 0 : model.matcap.id)
  }
  static model(model, position) { Draw.model(model, position, Vec3.zero, Vec3.one) }
  static actor(model, actor) { Draw.model(model, actor.position, actor.rotation, actor.scale) }
  foreign static reflection_(mesh, texture, position, rotation, scale, tint, shader, specular, matcap, plane)
  foreign static blend_(mesh, texture, position, rotation, scale, tint, shader, specular, matcap)
  foreign static rect_(x, y, width, height, color)
  static reflection(model, position, rotation, scale) { reflection(model, position, rotation, scale, 0) }
  static reflection(model, position, rotation, scale, plane) {
    reflection_(model.mesh, model.texture == null ? 0 : model.texture.id, position, rotation, scale, model.tint, model.shader == null ? 0 : model.shader.id, model.specular, model.matcap == null ? 0 : model.matcap.id, plane)
  }
  static blend(model, position, rotation, scale) {
    blend_(model.mesh, model.texture == null ? 0 : model.texture.id, position, rotation, scale, model.tint, model.shader == null ? 0 : model.shader.id, model.specular, model.matcap == null ? 0 : model.matcap.id)
  }
  static rect(x, y, width, height, color) { rect_(x, y, width, height, color) }
  static clear(color) { clear_(color) }
  static wind(velocity) { wind_(velocity) }
  static light(direction, color, ambient) { light_(direction, color, ambient) }
  static bounce(color) { bounce_(color) }
  static shadowActor(model, actor, strength) { shadowModel_(model.mesh, actor.position, actor.rotation, actor.scale, strength) }
  static shadow(position, radius, strength) { shadow_(position, radius, strength) }
  foreign static contact_(position, radius, strength, floor)
  static contact(position, radius, strength) { contact_(position, radius, strength, null) }
  static contact(position, radius, strength, floor) { contact_(position, radius, strength, floor) }
  static shadow(position, radius, strength, lift) { shadow_(position, radius, strength, lift) }
  static fog(color, start, end) { fog_(color, start, end) }
}

class Sun {
  static direction(azimuth, elevation) {
    var a = azimuth * 0.017453292519943295
    var e = elevation * 0.017453292519943295
    var c = Math.cos(e)
    return Vec3.new(-Math.sin(a) * c, -Math.sin(e), -Math.cos(a) * c)
  }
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

class Scene {
  construct new() {}
  params { _params == null ? (_params = {}) : _params }
  params_=(value) { _params = value }
  static goTo(spec) { Game.request_(spec, {}) }
  static goTo(spec, params) { Game.request_(spec, params) }
  leave() {}
  world() {}
  menu() {}
  setup() {}
  update(dt) {}
  draw() {}
  save() { [] }
  load(state) {}
}

class World {
  construct new() {
    _gravity = Vec3.new(0, -9.8, 0)
  }
  gravity { _gravity }
  gravity=(value) { _gravity = value }
  sunDirection { _sunDirection }
  sunDirection=(value) { _sunDirection = value }
  sunColor { _sunColor }
  sunColor=(value) { _sunColor = value }
  ambient { _ambient }
  ambient=(value) { _ambient = value }
  bounce { _bounce }
  bounce=(value) { _bounce = value }
  fogColor { _fogColor }
  fogColor=(value) { _fogColor = value }
  fogStart { _fogStart }
  fogStart=(value) { _fogStart = value }
  fogEnd { _fogEnd }
  fogEnd=(value) { _fogEnd = value }
  clear { _clear }
  clear=(value) { _clear = value }
  static current { __current }
  static gravity { __current == null ? Vec3.new(0, -9.8, 0) : __current.gravity }
  static set_(world) { __current = world }
  static apply_(world) {
    __current = world
    if (world.sunDirection != null && world.sunColor != null && world.ambient != null) Draw.light(world.sunDirection, world.sunColor, world.ambient)
    if (world.bounce != null) Draw.bounce(world.bounce)
    if (world.fogColor != null && world.fogStart != null && world.fogEnd != null) Draw.fog(world.fogColor, world.fogStart, world.fogEnd)
    if (world.clear != null) Draw.clear(world.clear)
  }
}

class Game is Scene {
  construct new() {}
  static spec_ { __spec == null ? "" : __spec }
  static shared { __shared == null ? (__shared = {}) : __shared }
  static run(game) { run(game, "") }
  static run(game, spec) {
    if (!(game is Scene)) Fiber.abort("%(game.type.name) must extend Scene")
    __game = game
    __spec = spec
    game.params_ = __nextParams == null ? {} : __nextParams
    __nextParams = null
  }
  static ready_ { __game != null }
  static start_() { __game.setup() }
  static leave_() { __game.leave() }
  static take_ {
    var spec = __next
    __next = null
    return spec
  }
  static request_(spec, params) {
    if (!(spec is String) || !spec.contains(":")) Fiber.abort("Scene.goTo expects \"path/module.wren:ClassName\", got %(spec)")
    if (!(params is Map)) Fiber.abort("Scene.goTo params must be a Map")
    var packed = pack_(params, "Scene.goTo params", 0)
    __next = spec
    __nextParams = unpack_(packed)
  }
  static less_(a, b) {
    var x = a.bytes
    var y = b.bytes
    var n = Math.min(x.count, y.count)
    for (i in 0...n) if (x[i] != y[i]) return x[i] < y[i]
    return x.count < y.count
  }
  static pack_(value, what, depth) {
    if (value == null || value is Bool || value is Num || value is String) return value
    if (depth > 16) Fiber.abort("%(what) is nested too deeply")
    if (value is List) {
      var out = [0]
      for (item in value) out.add(pack_(item, what, depth + 1))
      return out
    }
    if (value is Map) {
      var keys = []
      for (key in value.keys) {
        if (!(key is String)) Fiber.abort("%(what) map keys must be strings")
        keys.add(key)
      }
      keys.sort {|a, b| less_(a, b) }
      var out = [1]
      for (key in keys) {
        out.add(key)
        out.add(pack_(value[key], what, depth + 1))
      }
      return out
    }
    Fiber.abort("%(what) accepts only null, bool, number, string, List and Map (got %(value.type.name))")
  }
  static unpack_(value) {
    if (!(value is List)) return value
    if (value[0] == 0) {
      var items = []
      for (i in 1...value.count) items.add(unpack_(value[i]))
      return items
    }
    var out = {}
    var i = 1
    while (i < value.count) {
      out[value[i]] = unpack_(value[i + 1])
      i = i + 2
    }
    return out
  }
  static time { __time == null ? 0 : __time }
  static update_(dt) {
    var step = dt - (__carry || 0)
    var next = Game.time + step
    __carry = next - Game.time - step
    __time = next
    Scheduler.pump_()
    var world = __game.world()
    if (world != null) World.set_(world)
    __game.update(dt)
    if (world is PhysicsWorld && world.alive) world.update(dt)
    Camera.update_(dt)
  }
  static draw_() {
    Camera.apply_()
    Draw.time_(Game.time)
    var world = __game.world()
    if (world != null) World.apply_(world)
    __game.draw()
    __game.menu()
  }
  static save_() { [spec_, pack_(__game.params, "scene params", 0), pack_(shared, "Game.shared", 0), __game.save(), Camera.state, Game.time, __carry || 0] }
  static specOf_(state) { state[0] }
  static prepare_(state) { __nextParams = unpack_(state[1]) }
  static load_(state) {
    __next = null
    __nextParams = null
    __game.params_ = unpack_(state[1])
    __shared = unpack_(state[2])
    __game.load(state[3])
    Camera.state = state[4]
    __time = state[5]
    __carry = state[6]
  }
}

Camera.init_()
