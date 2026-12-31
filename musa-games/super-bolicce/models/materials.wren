import "models/shape" for Shape
import "models/neon" for Neon

class Materials {
  static on { true }

  static pools_(z) {
    var k = 0.8
    for (l in [3.0, 8.0, 12.5, 17.8]) k = k + 0.4 * (1 - (z - l).abs / 2.2).max(0)
    return k
  }

  static rows_ { [0, 1.4, 3, 5.2, 8, 10.2, 12.5, 15, 16.4, 17.7, 18.5] }

  static gutterStyle { __style == null ? 4 : __style }
  static gutterStyle=(value) { __style = value }

  static gutterWall { [Vec4.new(0.11, 0.11, 0.125, 1), Vec4.new(0.2, 0.21, 0.24, 1), Vec4.new(0.3, 0.32, 0.37, 1), Vec4.new(0.035, 0.04, 0.055, 1)][gutterStyle - 1] }

  static gutter(shape, side, inner, width, depth, end) {
    var style = gutterStyle - 1
    var color = [Vec4.new(0.1, 0.1, 0.11, 1), Vec4.new(0.22, 0.23, 0.26, 1), Vec4.new(0.42, 0.45, 0.52, 1), Vec4.new(0.05, 0.055, 0.075, 1)][style]
    var tones = [[0.35, 0.3, 0.4, 0.55, 0.75, 1.0, 1.3, 1.6, 1.25],
                 [0.5, 0.55, 0.65, 0.75, 0.9, 1.25, 1.75, 1.2, 0.8],
                 [0.3, 0.35, 0.5, 0.7, 0.9, 1.15, 1.45, 1.05, 0.65],
                 [2.2, 1.1, 0.55, 0.3, 0.25, 0.4, 0.65, 0.95, 0.7]][style]
    var lip = [Vec4.new(0.5, 0.52, 0.57, 1), Vec4.new(0.34, 0.36, 0.4, 1), Vec4.new(0.68, 0.71, 0.78, 1), Vec4.new(0.16, 0.18, 0.23, 1)][style]
    var zs = [0, 4, 8, 11, 13, 15, 16.4, 17.7, 18.5, end]
    var rim = style == 3 ? 0.012 : 0.008
    var half = width / 2 - rim
    var middle = inner + width / 2
    var radius = (half * half + depth * depth) / (2 * depth)
    var reach = (half / radius).asin
    var steps = tones.count - 1
    var light = Fn.new {|z| z < 13 ? 0.9 : 0.9 + (z - 13) * 0.06 }

    for (j in 0...zs.count - 1) {
      var first = shape.count
      for (z in [zs[j], zs[j + 1]]) {
        for (i in 0..steps) {
          var angle = (i / steps * 2 - 1) * reach
          var across = side > 0 ? angle : -angle
          var k = tones[i] * light.call(z)
          shape.color = Vec4.new((color.x * k).min(1), (color.y * k).min(1), (color.z * k).min(1), 1)
          shape.vertex(Vec3.new(side * middle + radius * across.sin, radius - depth - radius * across.cos, z), Vec3.new(-across.sin, across.cos, 0))
        }
      }
      for (i in 0...steps) {
        var a = first + i
        var b = a + steps + 1
        if (side > 0) {
          shape.face(a, b, b + 1)
          shape.face(a, b + 1, a + 1)
        } else {
          shape.face(a, a + 1, b + 1)
          shape.face(a, b + 1, b)
        }
      }
    }

    if (style == 3 && Neon.spill != null) spill_(Neon.spill, side, middle, radius, depth, reach, steps, zs)

    for (edge in [inner, inner + width - rim]) {
      var glow = style == 3 && edge == inner
      var into = glow ? Neon.solid : shape
      into.bake = glow ? null : Fn.new {|p| light.call(p.z) }
      into.color = glow ? Vec4.white : lip
      into.sheet([Math.min(side * edge, side * (edge + rim)), Math.max(side * edge, side * (edge + rim))], zs, Fn.new {|x, z| Vec3.new(x, 0, z) }, Vec3.new(0, 1, 0))
      into.bake = null
    }
  }

  static spill_(shape, side, middle, radius, depth, reach, steps, zs) {
    var weights = [0.14, 0.055, 0.013, 0]
    var lift = radius - 0.0015
    for (j in 0...zs.count - 1) {
      var first = shape.count
      for (z in [zs[j], zs[j + 1]]) {
        for (i in 0...weights.count) {
          var angle = (i / steps * 2 - 1) * reach
          var across = side > 0 ? angle : -angle
          shape.color = Vec4.new(1, 1, 1, weights[i])
          shape.vertex(Vec3.new(side * middle + lift * across.sin, radius - depth - lift * across.cos, z), Vec3.new(-across.sin, across.cos, 0))
        }
      }
      for (i in 0...weights.count - 1) {
        var a = first + i
        var b = a + weights.count
        if (side > 0) {
          shape.face(a, b, b + 1)
          shape.face(a, b + 1, a + 1)
        } else {
          shape.face(a, a + 1, b + 1)
          shape.face(a, b + 1, b)
        }
      }
    }
  }

  static rail(shape, side, x0, x1, y, floor, z1) {
    var zs = []
    for (z in rows_) {
      if (z < z1) zs.add(z)
    }
    zs.add(z1)
    var strips = [[x0, y, x0 + 0.01, y, 0.22, 0.2], [x0 + 0.01, y, x1, y, 0.09, 0.035], [x1, y, x1 + 0.035, 0, 0.035, 0.025], [x1 + 0.035, 0, x1 + 0.036, floor, 0.025, 0.015]]
    for (strip in strips) {
      var xa = side * strip[0]
      var xb = side * strip[2]
      var ya = strip[1]
      var yb = strip[3]
      var first = shape.count
      var normal = Vec3.new(side * (ya - yb), (strip[2] - strip[0]), 0).normalized
      for (z in zs) {
        var k = 0.75 + 0.25 * pools_(z)
        for (end in [[xa, ya, strip[4]], [xb, yb, strip[5]]]) {
          var tone = end[2] * k
          shape.color = Vec4.new(tone.min(1), (tone * 1.03).min(1), (tone * 1.12).min(1), 1)
          shape.vertex(Vec3.new(end[0], end[1], z), normal)
        }
      }
      for (j in 0...zs.count - 1) {
        var a = first + j * 2
        if (side > 0) {
          shape.face(a, a + 2, a + 3)
          shape.face(a, a + 3, a + 1)
        } else {
          shape.face(a, a + 1, a + 3)
          shape.face(a, a + 3, a + 2)
        }
      }
    }
  }

  static chrome(shape, side, x0, x1, y, z0, z1) {
    var zs = [z0]
    for (z in rows_) {
      if (z > z0 && z < z1) zs.add(z)
    }
    zs.add(z1)
    shape.color = Vec4.new(0.2, 0.2, 0.225, 1)
    shape.bake = Fn.new {|p| (p.x.abs - x0).abs < (p.x.abs - x1).abs ? pools_(p.z) : 0.4 * pools_(p.z) }
    shape.sheet([Math.min(side * x0, side * x1), Math.max(side * x0, side * x1)], zs, Fn.new {|x, z| Vec3.new(x, y, z) }, Vec3.new(0, 1, 0))
    shape.bake = null
  }

  static varnishTop(shape, side, x0, x1, y, z0, z1) {
    var w = x1 - x0
    var xs = [side * x0, side * (x0 + w * 0.35), side * (x0 + w * 0.55), side * (x0 + w * 0.75), side * x1]
    if (side < 0) xs = xs[-1..0]
    var zs = [z0]
    for (z in rows_) {
      if (z > z0 && z < z1) zs.add(z)
    }
    zs.add(z1)
    shape.uv = Fn.new {|p| Vec2.new((p.x.abs - x0) * 1.6, 0.5) }
    shape.color = Vec4.new(0.3, 0.25, 0.22, 1)
    shape.bake = Fn.new {|p| (((p.x.abs - x0) / w - 0.55).abs < 0.05 ? 1.9 : 0.8) * pools_(p.z) }
    shape.sheet(xs, zs, Fn.new {|x, z| Vec3.new(x, y, z) }, Vec3.new(0, 1, 0))
    shape.bake = null
  }

  static varnishSide(shape, x, sign, y0, y1, z0, z1) {
    var h = y1 - y0
    var ys = [y0, y0 + h * 0.55, y0 + h * 0.76, y0 + h * 0.86, y1]
    var tones = [0.3, 0.75, 1.9, 0.8, 1.15]
    var zs = [z0]
    for (z in rows_) {
      if (z > z0 && z < z1) zs.add(z)
    }
    zs.add(z1)
    if (sign > 0) zs = zs[-1..0]
    shape.uv = Fn.new {|p| Vec2.new(p.y * 0.9, 0.5) }
    shape.color = Vec4.new(0.3, 0.25, 0.22, 1)
    shape.bake = Fn.new {|p|
      var tone = tones[0]
      for (i in 0...ys.count) {
        if ((p.y - ys[i]).abs < 0.001) tone = tones[i]
      }
      return tone * pools_(p.z)
    }
    shape.sheet(zs, ys, Fn.new {|z, y| Vec3.new(x, y, z) }, Vec3.new(-sign, 0, 0))
    shape.bake = null
  }
}
