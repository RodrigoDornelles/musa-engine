import "models/shape" for Shape
import "models/lane" for Lane
import "models/logo" for Logo
import "models/tv" for Tv
import "config/palette" for Palette

class Glow {
  static beamsOn { __beamsOn == null ? true : __beamsOn }
  static beamsOn=(value) { __beamsOn = value }

  static neon(alpha) { Palette.neon(alpha) }

  static quad_(shape, points, colors) {
    var up = Vec3.new(0, 1, 0)
    var first = shape.count
    for (i in 0...4) {
      shape.color = colors[i]
      shape.vertex(points[i], up)
    }
    shape.face(first, first + 1, first + 2)
    shape.face(first, first + 2, first + 3)
  }

  static ring_(shape, center, right, up, halfW, halfH, margin, alpha) {
    var inner = [center - right * halfW + up * halfH, center + right * halfW + up * halfH, center + right * halfW - up * halfH, center - right * halfW - up * halfH]
    var w = halfW + margin
    var h = halfH + margin
    var outer = [center - right * w + up * h, center + right * w + up * h, center + right * w - up * h, center - right * w - up * h]
    var on = neon(alpha)
    var off = neon(0)
    for (i in 0...4) {
      var j = (i + 1) % 4
      quad_(shape, [outer[i], outer[j], inner[j], inner[i]], [off, off, on, on])
    }
  }

  static halo() {
    var shape = Shape.new()
    var on = neon(0.42)
    var off = neon(0)
    for (side in [-1, 1]) {
      for (band in [[Lane.halfWidth - 0.07, off, Lane.halfWidth, on], [Lane.halfWidth + 0.008, on, Lane.halfWidth + 0.065, off]]) {
        var a = side * band[0]
        var b = side * band[2]
        quad_(shape, [Vec3.new(a, 0.002, 0), Vec3.new(a, 0.002, Lane.end), Vec3.new(b, 0.002, Lane.end), Vec3.new(b, 0.002, 0)], [band[1], band[1], band[3], band[3]])
      }
    }
    ring_(shape, Vec3.new(0, (Tv.bottom + Tv.top) / 2, Tv.z + 0.005), Vec3.new(-1, 0, 0), Vec3.new(0, 1, 0), Tv.halfWidth + 0.07, (Tv.top - Tv.bottom) / 2 + 0.07, 0.13, 0.55)
    return shape.model()
  }

  static flicker(time, seed) {
    var k = 0.93 + 0.05 * (time * 11 + seed * 5).sin * (time * 6.7 + seed * 3).sin + 0.02 * (time * 29 + seed).sin
    var phase = (time + seed * 3.7) % 11
    if (phase < 0.32) k = k * ((phase * 19).floor % 2 == 0 ? 0.45 : 0.9)
    return k
  }

  static sign(side) {
    var center = Vec3.new(side * (3.0 - 0.025), 1.6, 4.5)
    var right = Vec3.new(0, 0, side * 160 * 3.3 / 260)
    var up = Vec3.new(0, 80 * 0.85 / 100, 0)
    var positions = [center - right + up, center + right + up, center + right - up, center - right - up]
    var uvs = [Vec2.new(0, 0), Vec2.new(1, 0), Vec2.new(1, 1), Vec2.new(0, 1)]
    var normal = Vec3.new(0, 1, 0)
    var model = Model.mesh(positions, [0, 1, 2, 0, 2, 3], Vec4.white, [normal, normal, normal, normal], uvs)
    model.texture = Logo.glowTexture
    return model
  }

  static beam(direction) {
    var shape = Shape.new()
    var color = Fn.new {|a| Vec4.new(1.0, 0.93, 0.86, a) }
    var none = color.call(0)
    var reach = (Lane.poolX - Lane.spotX) * direction
    var levels = [[0, 0, 0.09, color.call(0.34)], [-1.41, reach / 2, 0.2, color.call(0.13)], [-2.895, reach, 0.34, color.call(0.035)]]
    for (i in 0...2) {
      var a = levels[i]
      var b = levels[i + 1]
      for (edge in [-1, 1]) {
        quad_(shape, [Vec3.new(a[1], a[0], 0), Vec3.new(a[1] + edge * a[2], a[0], 0), Vec3.new(b[1] + edge * b[2], b[0], 0), Vec3.new(b[1], b[0], 0)], [a[3], none, none, b[3]])
      }
    }
    return shape.model()
  }

  static streak { __streak == null ? 0 : __streak }
  static streak=(value) { __streak = value }

  static reflection() {
    var shape = Shape.new()
    var color = Fn.new {|a| Vec4.new(1.0, 0.93, 0.86, a) }
    var none = color.call(0)
    var stops = [[0, 0], [1.4, 0.09], [3, 0.2], [5.5, 0.05], [8, 0.17], [10.5, 0.05], [12.5, 0.14], [15.5, 0.04], [17, 0]]
    for (i in 0...stops.count - 1) {
      var a = stops[i]
      var b = stops[i + 1]
      for (edge in [-0.065, 0.065]) {
        quad_(shape, [Vec3.new(0, 0.0025, a[0]), Vec3.new(edge, 0.0025, a[0]), Vec3.new(edge, 0.0025, b[0]), Vec3.new(0, 0.0025, b[0])], [color.call(a[1]), none, none, color.call(b[1])])
      }
    }
    return shape.model()
  }

  static sparkPoints {
    if (__points == null) {
      __points = []
      for (side in [-1, 1]) {
        for (spot in [[-1.4, 0.36], [0.2, -0.3], [1.45, 0.3], [-0.5, 0.2], [0.9, -0.38]]) __points.add(Vec3.new(side * 2.9, 1.6 + spot[1], 4.5 + spot[0]))
      }
    }
    return __points
  }

  static spark() {
    var shape = Shape.new()
    var core = Vec4.new(1, 0.95, 1, 0.95)
    var none = Vec4.new(1, 0.7, 1, 0)
    var o = Vec3.zero
    for (arm in [[1, 0], [-1, 0], [0, 1], [0, -1]]) {
      var tip = Vec3.new(arm[0], arm[1], 0)
      var across = Vec3.new(-arm[1], arm[0], 0) * 0.14
      quad_(shape, [o, across, tip, o - across], [core, none, none, none])
    }
    return shape.model()
  }

  static runnerLength { 1.6 }

  static runner() {
    var shape = Shape.new()
    var off = Vec4.new(1.0, 0.75, 1.0, 0)
    var on = Vec4.new(1.0, 0.75, 1.0, 0.95)
    for (side in [-1, 1]) {
      var x0 = side * (Lane.halfWidth - 0.008)
      var x1 = side * (Lane.halfWidth + 0.018)
      for (half in [[0, 0.8, off, on], [0.8, runnerLength, on, off]]) {
        quad_(shape, [Vec3.new(x0, 0.004, half[0]), Vec3.new(x1, 0.004, half[0]), Vec3.new(x1, 0.004, half[1]), Vec3.new(x0, 0.004, half[1])], [half[2], half[2], half[3], half[3]])
      }
    }
    return shape.model()
  }
}
