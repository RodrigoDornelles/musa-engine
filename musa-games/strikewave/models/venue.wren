import "models/shape" for Shape
import "models/logo" for Logo
import "models/lane" for Lane
import "models/tv" for Tv
import "config/tuning" for Tuning
import "config/settings" for Settings
import "models/neon" for Neon

class Venue {
  static clear { Vec4.new(0.032, 0.032, 0.038, 1) }
  static wallX { 2.75 }
  static signZ { 7.4 }
  static wallTop { 2.5 }
  static ceiling { 3.0 }
  static back { 19.87 }
  static front { -8 }

  static light(world) {
    world.sunDirection = Sun.direction(160, 55)
    world.sunColor = Settings.flat ? Vec3.zero : Vec3.new(0.54, 0.52, 0.49)
    world.ambient = Settings.flat ? Vec3.new(0.85, 0.85, 0.86) : Vec3.new(0.56, 0.56, 0.58)
    world.bounce = Settings.flat ? Vec3.new(0.85, 0.85, 0.86) : Vec3.new(0.32, 0.3, 0.29)
    world.clear = clear
    var range = Tuning.hazeRanges[Tuning.haze]
    if (range != null) {
      world.fogColor = Vec3.zero
      world.fogStart = range[0]
      world.fogEnd = range[1]
    }
  }

  static build(high) {
    var shape = Shape.new()
    var lamps = Tuning.haze > 0 ? Shape.new() : shape
    room_(shape, high)
    floor_(shape, high)
    signs_(shape)
    for (side in [-1, 1]) relief_(shape, side)
    if (high) {
      ceiling_(shape, lamps)
      spots_(shape, lamps)
      for (side in [-1, 1]) returns_(shape, side)
    } else {
      lamps_(lamps)
    }
    return [shape.model(), Tuning.haze > 0 ? lamps.model() : null]
  }

  static wallTone_(y, z) {
    var base = y < 0.93 ? Vec3.new(0.125, 0.105, 0.092) : Vec3.new(0.165, 0.163, 0.172)
    var k = y > 2.45 ? 0.35 : (y > 2.0 ? 0.6 : 1.0)
    k = k * (0.3 + 0.7 * ((y + 0.06) / 0.6).clamp(0, 1))
    k = k * (0.75 + 0.25 * (z / back).clamp(0, 1))
    return Vec4.new(base.x * k, base.y * k, base.z * k, 1)
  }

  static posts_ { [2.6, 10.6, 15.8] }

  static nearPosts_ { [2.6, 10.6] }

  static corner_(z) {
    var k = 0.45 + 0.55 * ((back - z) / 1.2).clamp(0, 1)
    for (post in nearPosts_) {
      var away = (post - z).max(z - post - 0.4).max(0)
      k = k.min(0.45 + 0.55 * (away / 0.35).clamp(0, 1))
    }
    return k
  }

  static dim_(color, k) { Vec4.new(color.x * k, color.y * k, color.z * k, color.w) }

  static shade_(x, y) {
    var k = 0.5 + 0.5 * ((wallX - x.abs) / 0.4).clamp(0, 1)
    if (y > Tv.bottom - 0.1 && y < Tv.top + 0.1) k = k * (0.4 + 0.6 * ((x.abs - Tv.halfWidth - 0.07) / 0.3).clamp(0, 1))
    if (x.abs < Tv.halfWidth + 0.1 && y < Tv.bottom) k = k * (1 - 0.6 * ((y - 0.55) / (Tv.bottom - 0.62)).clamp(0, 1))
    return k
  }

  static room_(shape, high) {
    var ys = [-0.06, 0.55, 0.75, 0.92, 0.94, 1.18, 2.02, 2.45, wallTop]
    var zs = high ? [front, -2, 0.25, 2.25, 2.6, 3, 4.9, 5.75, 7.4, 9.05, 9.9, 10.25, 10.6, 11, 11.35, 15.8, 18.67, back] : [front, 2, 4.9, 5.75, 7.4, 9.05, 9.9, 10.5, 15, 18.67, back]
    for (side in [-1, 1]) {
      shape.paint = Fn.new {|p| dim_(wallTone_(p.y, p.z), corner_(p.z)) }
      if (high) spillWall_(side)
      shape.sheet(side > 0 ? zs[-1..0] : zs, ys, Fn.new {|z, y| Vec3.new(side * wallX, y, z) }, Vec3.new(-side, 0, 0))
    }
    shape.paint = Fn.new {|p| dim_(wallTone_(p.y, back * 0.8), shade_(p.x, p.y)) }
    var at = Fn.new {|x, y| Vec3.new(x, y, back) }
    shape.sheet([-wallX, -2.6, -1.9, -1.57, -1.3, -0.85, 0, 0.85, 1.3, 1.57, 1.9, 2.6, wallX], [0.55, 0.82, 0.94, 1.4, 2.0, 2.48, wallTop], at, Vec3.new(0, 0, -1))
    for (side in [-1, 1]) shape.sheet(side < 0 ? [-wallX, -0.85] : [0.85, wallX], [-Lane.pitDepth, 0.2, 0.55], at, Vec3.new(0, 0, -1))
    shape.paint = Fn.new {|p|
      var k = ((p.y + Lane.pitDepth) / (Lane.pitDepth + 0.55)).clamp(0, 1)
      return Vec4.new(0.004 + 0.1 * k * k, 0.004 + 0.095 * k * k, 0.006 + 0.11 * k * k, 1)
    }
    shape.sheet([-0.76, 0, 0.76], [-Lane.pitDepth, -0.4, -0.15, 0.1, 0.3, 0.55], Fn.new {|x, y| Vec3.new(x, y, 19.845) }, Vec3.new(0, 0, -1))
    shape.paint = null
  }

  static spillWall_(side) {
    var spill = Neon.spill
    spill.paint = Fn.new {|p|
      var away = (((p.z - signZ).abs - 1.65).max(0) / 0.85).max(((p.y - 1.6).abs - 0.42).max(0) / 0.43)
      return Vec4.new(1, 1, 1, 0.14 * (1 - away).max(0))
    }
    var zs = [4.9, 5.75, 7.4, 9.05, 9.9]
    spill.sheet(side > 0 ? zs[-1..0] : zs, [0.75, 1.18, 2.02, 2.45], Fn.new {|z, y| Vec3.new(side * (wallX - 0.004), y, z) }, Vec3.new(-side, 0, 0))
    spill.paint = null
  }

  static floor_(shape, high) {
    shape.paint = Fn.new {|p|
      var k = (p.x.abs < 1.0 ? 0.5 : 0.85) * (0.65 + 0.35 * (p.z / back).clamp(0, 1))
      k = k * (0.25 + 0.75 * ((wallX - p.x.abs) / 0.4).clamp(0, 1))
      return Vec4.new(0.075 * k, 0.07 * k, 0.08 * k, 1)
    }
    for (side in [-1, 1]) {
      var xs = side < 0 ? [-wallX, -2.6, -1.5, -0.85] : [0.85, 1.5, 2.6, wallX]
      shape.sheet(xs, [front, 0, 6, 12, 17, back], Fn.new {|x, z| Vec3.new(x, -0.06, z) }, Vec3.new(0, 1, 0))
    }
    shape.paint = null
  }

  static signs_(shape) {
    shape.color = Vec4.new(0.035, 0.035, 0.042, 1)
    var w = Tv.halfWidth + 0.07
    var low = Tv.bottom - 0.07
    var high = Tv.top + 0.07
    shape.front(-w, w, low, high, Tv.z + 0.02)
    shape.color = Vec4.new(0.22, 0.22, 0.24, 1)
    shape.front(-w, w, low - 0.015, low, Tv.z + 0.01)
    shape.front(-w, w, high, high + 0.015, Tv.z + 0.01)
    shape.color = Vec4.new(0.028, 0.026, 0.032, 1)
    for (side in [-1, 1]) shape.side(side * (wallX - 0.01), 1.06, 2.14, signZ - 1.85, signZ + 1.85, -side)
  }

  static sign(side, core) {
    var shape = Shape.new()
    Logo.tube(shape, Vec3.new(side * (wallX - 0.04), 1.6, signZ), Vec3.new(0, 0, side), Vec3.new(-side, 0, 0), 3.3, 0.85, core)
    return shape.model()
  }

  static relief_(shape, side) {
    var inner = side * (wallX - 0.16)
    var wall = side * wallX
    for (z in posts_) {
      var shade = nearPosts_.contains(z) ? 1 : 0.82
      shape.paint = Fn.new {|p|
        var k = p.y < 0.25 ? 0.15 + 1.6 * (p.y + 0.06).max(0) : 0.65 + 0.35 * ((p.y - 0.25) / 1.15).clamp(0, 1)
        k = k * shade
        return Vec4.new(0.27 * k, 0.25 * k, 0.29 * k, 1)
      }
      for (band in [[-0.06, 0.25], [0.25, 1.4], [1.4, wallTop]]) shape.front(inner.min(wall), inner.max(wall), band[0], band[1], z)
      shape.paint = Fn.new {|p| dim_(p.y < 0.5 ? Vec4.new(0.05, 0.045, 0.055, 1) : Vec4.new(0.11, 0.1, 0.12, 1), shade) }
      for (band in [[-0.06, 1.4], [1.4, wallTop]]) shape.side(inner, band[0], band[1], z, z + 0.4, -side)
    }
    shape.paint = null
    var ledge = side * (wallX - 0.09)
    var zs = [front, 2.6, 10.6, 15.8, back]
    for (i in 0...zs.count - 1) {
      shape.color = Vec4.new(0.25, 0.2, 0.17, 1)
      shape.top(ledge.min(wall), ledge.max(wall), zs[i], zs[i + 1], 0.95)
      shape.color = Vec4.new(0.075, 0.06, 0.055, 1)
      shape.side(ledge, 0.89, 0.95, zs[i], zs[i + 1], -side)
    }
  }

  static spots_(shape, lamps) {
    for (z in Lane.spotZ) {
      for (side in [-1, 1]) {
        var x = side * Lane.spotX
        shape.color = Vec4.new(0.16, 0.15, 0.17, 1)
        shape.front(x - 0.11, x + 0.11, 2.86, ceiling, z - 0.11)
        shape.side(x - side * 0.11, 2.86, ceiling, z - 0.11, z + 0.11, -side)
        lamps.color = Vec4.new(1.0, 0.97, 0.92, 1)
        lamps.lit(Vec3.new(x - 0.09, 2.86, z - 0.09), Vec3.new(x + 0.09, 2.86, z - 0.09), Vec3.new(x + 0.09, 2.86, z + 0.09), Vec3.new(x - 0.09, 2.86, z + 0.09))
      }
    }
  }

  static rows_ { [-1.55, 0, 1.55] }

  static glow_(p) {
    var across = 10
    for (c in rows_) across = across.min((p.x - c).abs - 0.14)
    var near = (1 - across.max(0) / 0.42).max(0)
    var k = 0.035 + 0.27 * near * near
    return Vec4.new(k, k * 0.97, k * 0.96, 1)
  }

  static lamps_(shape) {
    shape.color = Vec4.new(0.95, 0.93, 0.89, 1)
    for (c in rows_) shape.lit(Vec3.new(c - 0.14, ceiling, -6), Vec3.new(c + 0.14, ceiling, -6), Vec3.new(c + 0.14, ceiling, back - 0.1), Vec3.new(c - 0.14, ceiling, back - 0.1))
  }

  static ceiling_(shape, lamps) {
    var inner = 2.35
    var xs = [-inner]
    for (c in rows_) xs.addAll([c - 0.56, c - 0.14, c + 0.14, c + 0.56])
    xs.add(inner)
    var zs = [front]
    var z = -6
    while (z < back - 0.7) {
      zs.addAll([z, z + 2.93])
      z = z + 3
    }
    zs.add(back)
    for (j in 0...zs.count - 1) {
      var z0 = zs[j]
      var z1 = zs[j + 1]
      var lampRow = z0 >= -6 && ((z0 + 6) % 3).abs < 0.01
      for (i in 0...xs.count - 1) {
        var x0 = xs[i]
        var x1 = xs[i + 1]
        var lamp = lampRow && rows_.any {|c| (x0 - (c - 0.14)).abs < 0.01 }
        var into = lamp ? lamps : shape
        into.color = Vec4.new(0.95, 0.93, 0.89, 1)
        into.paint = lamp ? null : Fn.new {|p| glow_(p) }
        into.lit(Vec3.new(x0, ceiling, z0), Vec3.new(x1, ceiling, z0), Vec3.new(x1, ceiling, z1), Vec3.new(x0, ceiling, z1))
      }
    }
    shape.paint = null
    shape.paint = Fn.new {|p|
      var k = p.x.abs > inner + 0.1 ? 0.25 : 1.0
      return Vec4.new(0.2 * k, 0.18 * k, 0.2 * k, 1)
    }
    shape.quad(Vec3.new(-wallX, wallTop, front), Vec3.new(-inner, ceiling, front), Vec3.new(-inner, ceiling, back), Vec3.new(-wallX, wallTop, back))
    shape.quad(Vec3.new(inner, ceiling, front), Vec3.new(wallX, wallTop, front), Vec3.new(wallX, wallTop, back), Vec3.new(inner, ceiling, back))
    shape.quad(Vec3.new(-wallX, wallTop, back), Vec3.new(-inner, ceiling, back), Vec3.new(inner, ceiling, back), Vec3.new(wallX, wallTop, back))
    shape.paint = null
  }

  static returns_(shape, side) {
    var x = side * 1.25
    var x0 = x - 0.2
    var x1 = x + 0.2
    var hood = Vec4.new(0.15, 0.14, 0.16, 1)
    shape.paint = Fn.new {|p| dim_(hood, p.y < 0 ? 0.15 : 1.0) }
    shape.front(x0, x1, -0.06, 0.34, 0.15)
    shape.paint = null
    shape.color = Vec4.new(0.24, 0.23, 0.26, 1)
    shape.quad(Vec3.new(x0, 0.34, 0.15), Vec3.new(x0, 0.48, 0.3), Vec3.new(x1, 0.48, 0.3), Vec3.new(x1, 0.34, 0.15))
    shape.top(x0, x1, 0.3, 0.75, 0.48)
    shape.color = hood
    for (edge in [[x0, -1], [x1, 1]]) {
      shape.side(edge[0], -0.06, 0.34, 0.15, 0.75, edge[1])
      shape.side(edge[0], 0.34, 0.48, 0.3, 0.75, edge[1])
    }
    Neon.trim.color = Vec4.white
    Neon.trim.front(x0, x1, 0.3, 0.32, 0.145)
    shape.color = Vec4.new(0.11, 0.11, 0.12, 1)
    shape.front(x0, x1, 0.1, 0.17, -0.95)
    shape.top(x0, x1, -0.95, 0.15, 0.17)
    for (edge in [[x0, -1], [x1, 1]]) shape.side(edge[0], 0.1, 0.17, -0.95, 0.15, edge[1])
    var colors = [Vec4.new(0.3, 0.29, 0.32, 1), Vec4.new(0.17, 0.17, 0.19, 1), Vec4.new(0.3, 0.3, 0.3, 1)]
    var profile = [[-0.1, 0], [-0.081, 0.059], [-0.031, 0.095], [0.031, 0.095], [0.081, 0.059], [0.1, 0]]
    for (i in 0...6) {
      var color = colors[(i + (side > 0 ? 1 : 0)) % 3]
      var into = (i + (side > 0 ? 1 : 0)) % 3 == 2 ? Neon.trim : shape
      into.shift = Vec3.new(x + (i % 2 == 0 ? -0.1 : 0.1), 0.27, -0.78 + (i / 2).floor * 0.3)
      into.revolve(profile, 10, Fn.new {|band| color })
      into.shift = null
    }
  }
}
