import "config/style" for Style

class Skins {
  static pinOn { Style.pins > 0 }
  static wear { Style.wear }

  static variants { 4 }
  static variantOf(index) { [0, 2, 1, 3, 1, 0, 2, 0, 3, 1][index % 10] }
  static spinOf(index) { [0.3, 2.4, 4.5, 1.2, 5.6, 3.3, 0.9, 5.0, 2.0, 3.9][index % 10] }

  static level(variant) {
    var spread = 0.07 * Math.min(1, Math.min(wear, 1 - wear) * 4)
    return Math.clamp(wear + [-0.7, 1.0, 0.25, -0.25][variant] * spread, 0, 1)
  }

  static gloss(variant) {
    var l = level(variant)
    return 0.9 - 0.6 * l * l + [0.015, -0.02, 0.0, 0.025][variant] * l
  }

  static white(variant) {
    var warm = [0.0, 0.01, -0.008, 0.004][variant] * Math.min(1, wear * 4)
    return Vec4.new(0.91 + warm, 0.9, 0.88 - warm * 1.5, 1)
  }

  static red(variant) { mix_(Vec4.new(0.85, 0.05, 0.05, 1), Vec4.new(0.52, 0.17, 0.17, 1), level(variant)) }
  static blue(variant) { mix_(Vec4.new(0.04, 0.27, 0.78, 1), Vec4.new(0.11, 0.17, 0.33, 1), level(variant)) }

  static mix_(a, b, t) { Vec4.new(a.x + (b.x - a.x) * t, a.y + (b.y - a.y) * t, a.z + (b.z - a.z) * t, 1) }

  static pin(variant) {
    if (__pins == null) __pins = {}
    var l = level(variant)
    var key = "%(variant):%(l)"
    if (!__pins.containsKey(key)) __pins[key] = paint_(variant, l)
    return __pins[key]
  }

  static paint_(variant, level) {
    var size = 128
    var marks = List.filled(size * size, 0)
    var seed = variant * 911 + 17
    var strokes = (level * 90 + level * level * 260).floor
    for (i in 0...strokes) {
      if (i % 40 == 39 && Scheduler.running) Scheduler.yield()
      var n = seed + i * 7
      var x = noise_(n) * size
      var y = noise_(n + 1) * size
      if (noise_(n + 2) < 0.45) y = 16 + noise_(n + 3) * 52
      var angle = noise_(n + 4) * Math.tau
      var bend = (noise_(n + 5) - 0.5) * 0.5
      var length = 2 + (noise_(n + 6) * (3 + level * 4)).floor
      var strength = 0.35 + 0.3 * noise_(n + 3) + 0.1 * level
      for (s in 0...length) {
        splat_(marks, size, x, y, strength * (s == 0 || s == length - 1 ? 0.65 : 1))
        x = x + Math.cos(angle) * 0.8 + size
        y = y + Math.sin(angle) * 0.8 + size
        angle = angle + bend
      }
    }
    var clean = Vec4.new(1, 1, 1, 1)
    var cream = Vec4.new(0.99, 0.94, 0.79, 1)
    var old = Vec4.new(0.93, 0.8, 0.53, 1)
    var base = level < 0.5 ? mix_(clean, cream, level * 2) : mix_(cream, old, level * 2 - 1)
    var brown = Vec4.new(0.47, 0.34, 0.15, 1)
    var shades = []
    for (i in 0..16) shades.add(mix_(base, brown, i / 16))
    var colors = []
    for (y in 0...size) {
      if (y % 16 == 15 && Scheduler.running) Scheduler.yield()
      var foot = Math.clamp(1 - y / 24, 0, 1) * level * 0.4
      for (x in 0...size) {
        var i = y * size + x
        var grain = noise_(i + seed) > 1 - 0.035 * level ? 0.22 : 0
        colors.add(shades[(Math.min(1, marks[i] + foot + grain) * 16).floor])
      }
    }
    return Texture.pixels(size, size, colors)
  }

  static splat_(marks, size, x, y, strength) {
    var x0 = x.floor
    var y0 = y.floor
    var fx = x - x0
    var fy = y - y0
    for (dy in 0..1) {
      for (dx in 0..1) {
        var at = ((y0 + dy) % size) * size + ((x0 + dx) % size)
        var weight = (dx == 0 ? 1 - fx : fx) * (dy == 0 ? 1 - fy : fy)
        marks[at] = Math.max(marks[at], strength * Math.min(1, weight * 1.8))
      }
    }
  }

  static marble {
    if (__ball == null) {
      var colors = []
      for (y in 0...64) {
        if (y % 4 == 3 && Scheduler.running) Scheduler.yield()
        var up = (y + 0.5) / 32 - 1
        var ring = Math.sqrt(Math.max(0, 1 - up * up))
        for (x in 0...128) {
          var a = (x + 0.5) / 128 * Math.tau
          var px = Math.cos(a) * ring
          var pz = Math.sin(a) * ring
          var warp = wave_(px * 2.1, up * 2.6, pz * 2.1)
          var flow = Math.sin(px * 4 + up * 3 + warp * 3.2)
          var mix = Math.clamp(0.5 + 0.8 * flow, 0, 1)
          var vein = Math.max(0, 1 - Math.sin(pz * 5 - up * 4 + warp * 4.5).abs / 0.22)
          var cyan = Math.max(0, wave_(px * 3 + 2, up * 3 - 1, pz * 3) - 0.25)
          var shade = Math.min(1, 0.28 + 0.52 * mix + vein * 0.55 + cyan * 0.35)
          colors.add(Vec4.new(shade, shade, shade, 1))
        }
      }
      __ball = Texture.pixels(128, 64, colors)
    }
    return __ball
  }

  static wave_(x, y, z) { (Math.sin(x * 1.7 + Math.sin(z * 2.3 + y)) + Math.sin(y * 1.3 + Math.sin(x * 2.9)) + Math.sin(z * 1.9 + Math.sin(y * 2.1 + x))) / 2.2 }

  static noise_(i) {
    var v = Math.sin(i * 12.9898) * 437.585
    return v - v.floor
  }
}
