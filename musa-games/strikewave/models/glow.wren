import "models/shape" for Shape
import "models/lane" for Lane
import "models/logo" for Logo
import "models/tv" for Tv
import "models/venue" for Venue

class Glow {
  static beamsOn { __beamsOn == null ? true : __beamsOn }
  static beamsOn=(value) { __beamsOn = value }

  static beat { __beat == null ? 0 : __beat }
  static beat=(value) { __beat = value }

  static neon(alpha) { Vec4.new(1, 1, 1, alpha) }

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
    var center = Vec3.new(side * (Venue.wallX - 0.025), 1.6, Venue.signZ)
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

  static aura() {
    var shape = Shape.new()
    var off = Vec4.new(1, 1, 1, 0)
    var on = Vec4.new(1, 1, 1, 0.7)
    for (z in [0, Lane.end / 2]) {
      var far = z + Lane.end / 2
      quad_(shape, [Vec3.new(-0.07, 0, z), Vec3.new(0, 0, z), Vec3.new(0, 0, far), Vec3.new(-0.07, 0, far)], [off, on, on, off])
      quad_(shape, [Vec3.new(0, 0, z), Vec3.new(0.07, 0, z), Vec3.new(0.07, 0, far), Vec3.new(0, 0, far)], [on, off, off, on])
    }
    return shape.model()
  }

  static swell { __swell == null ? 0 : __swell }
  static swell=(value) { __swell = value }

  static count { __count == null ? 0 : __count }
  static count=(value) { __count = value }
  static strong { __strong == true }
  static strong=(value) { __strong = value }

  static runnerLength { 1.6 }

  static runner() {
    var shape = Shape.new()
    var off = Vec4.new(1, 1, 1, 0)
    var on = Vec4.new(1, 1, 1, 0.95)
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
