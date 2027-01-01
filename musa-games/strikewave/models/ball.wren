import "models/shape" for Shape
import "models/skins" for Skins
import "config/dimensions" for Dimensions
import "config/palette" for Palette

class Ball {
  static radius { Dimensions.ballRadius }
  static mass { 6.35 }

  static colors { Palette.sides }
  static color(index) { Palette.swatch(index) }

  static build(high) { build(high, 0) }
  static build(high, index) { build(high, index, 0) }
  static build(high, index, style) {
    var edge = 0.2.acos
    var polar = []
    var cap = high ? 7 : 4
    var belt = high ? 3 : 1
    for (i in 0...cap) polar.add(Math.pi - i / cap * edge)
    for (i in 0...belt) polar.add(Math.pi - edge - i / belt * (Math.pi - 2 * edge))
    for (i in 0..cap) polar.add(edge - i / cap * edge)
    var profile = []
    for (i in 0...polar.count) {
      var pole = i == 0 || i == polar.count - 1
      profile.add([Math.cos(polar[i]) * radius, pole ? 0 : Math.sin(polar[i]) * radius])
    }
    var dark = Vec4.new(0.11, 0.11, 0.135, 1)
    var body = style == 0 ? dark : color(index)
    var band = style == 1 ? dark : color(index)
    var shape = Shape.new()
    if (style == 2) shape.wrap = radius * 2
    shape.revolve(profile, high ? 24 : 16, Fn.new {|i| i >= cap && i < cap + belt ? band : body }, Vec3.new(0.5, 0.8, 0.33))
    return style == 2 ? shape.model(Skins.marble) : shape.model()
  }

  static holes(high) {
    var shape = Shape.new()
    shape.color = Vec4.new(0.02, 0.02, 0.03, 1)
    for (hole in [Vec3.new(0, 1, 0), Vec3.new(0.38, 0.9, 0.2), Vec3.new(0.02, 0.9, 0.43)]) disc_(shape, hole.normalized, high ? 10 : 6)
    return shape.model()
  }

  static disc_(shape, axis, segments) {
    var u = axis.cross(Vec3.new(0, 0, 1)).normalized
    var v = axis.cross(u)
    var spread = 0.15
    var lift = radius * 1.012
    var center = shape.vertex(axis * lift, axis)
    var ring = []
    for (s in 0...segments) {
      var a = s / segments * Math.tau
      var n = axis * Math.cos(spread) + (u * Math.cos(a) + v * Math.sin(a)) * Math.sin(spread)
      ring.add(shape.vertex(n * lift, n))
    }
    for (s in 0...segments) shape.face(center, ring[s], ring[(s + 1) % segments])
  }
}
