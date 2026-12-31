import "models/shape" for Shape
import "models/wood" for Wood
import "models/neon" for Neon
import "models/materials" for Materials
import "config/dimensions" for Dimensions

class Lane {
  static halfWidth { Dimensions.laneHalf }
  static gutterWidth { Dimensions.gutterWidth }
  static gutterDepth { 0.06 }
  static outerX { Dimensions.outerX }
  static railX { 0.85 }
  static wallWidth { 0.05 }
  static end { Dimensions.laneEnd }
  static approach { 4.57 }
  static pitEnd { Dimensions.pitEnd }
  static pitDepth { Dimensions.pitDepth }
  static wallStart { 17.7 }
  static underDepth { 0.5 }
  static reflectionAlpha { 0.72 }
  static spotZ { [3.5, 9.0] }
  static spotX { 1.55 }
  static poolX { 1.95 }

  static shine_(x, z) {
    var edge = ((x.abs - 0.36) / (halfWidth - 0.36)).clamp(0, 1)
    var along = 0
    for (s in [[2.1, 0.8], [4.6, 1], [9.6, 0.8], [12.5, 0.5], [15, 0.35]]) along = along.max(s[1] * (1 - (z - s[0]).abs / 2.6).max(0))
    return edge * along
  }

  static build(high) {
    var floor = Shape.new()
    floor.span = halfWidth * 2
    var light = Fn.new {|x, z|
      var k = z < 4 ? 0.90 - z * 0.025 : (z < 13 ? 0.80 : (z < 17.4 ? 0.80 + (z - 13) * 0.046 : 1.0))
      for (l in [3.0, 8.0, 12.5]) k = k + 0.16 * (1 - (z - l).abs / 1.6).max(0) * (1 - x.abs * 1.2).max(0)
      var edge = ((x.abs - 0.36) / 0.167).max(0)
      return k * (1 - 0.38 * edge)
    }
    var xs = [-halfWidth, -0.45, -0.36, -0.18, 0, 0.18, 0.36, 0.45, halfWidth]
    var zs = [0, 1.4, 3, 4.6, 6.4, 8, 9.6, 11, 12.5, 13.8, 15, 16.2, 17.4, 17.9, 18.4, 18.8, end]
    floor.bake = Fn.new {|p| light.call(p.x, p.z) }
    floor.sheet(xs, zs, Fn.new {|x, z| Vec3.new(x, 0, z) }, Vec3.new(0, 1, 0))
    if (high) {
      var spill = Neon.spill
      spill.paint = Fn.new {|p| Vec4.new(1, 1, 1, 0.45 * shine_(p.x, p.z)) }
      for (edge in [[-halfWidth, -0.45, -0.36], [0.36, 0.45, halfWidth]]) spill.sheet(edge, zs, Fn.new {|x, z| Vec3.new(x, 0.0015, z) }, Vec3.new(0, 1, 0))
      spill.paint = null
    }

    var boards = Shape.new()
    boards.span = halfWidth * 2
    boards.color = Vec4.new(0.78, 0.74, 0.70, 1)
    boards.bake = Fn.new {|p| 1.0 + p.z * 0.07 }
    boards.sheet([-railX, -0.45, 0, 0.45, railX], [-8, -approach, -3, -1.5, 0], Fn.new {|x, z| Vec3.new(x, 0, z) }, Vec3.new(0, 1, 0))
    var dim = Fn.new {|p| p.z < 13 ? 0.62 : 0.62 + (p.z - 13) * 0.04 }
    boards.bake = dim
    if (high) {
      boards.color = Vec4.new(0.42, 0.40, 0.38, 1)
      boards.top(-halfWidth, halfWidth, 0, end, -underDepth)
      boards.lit(Vec3.new(-halfWidth, -underDepth, end), Vec3.new(-halfWidth, 0, end), Vec3.new(halfWidth, 0, end), Vec3.new(halfWidth, -underDepth, end))
      boards.color = Vec4.new(0.55, 0.52, 0.50, 1)
      boards.bake = Fn.new {|p|
        var pool = 0
        for (z in spotZ) {
          var dx = (p.x.abs - poolX) / 0.62
          var dz = (p.z - z) / 1.5
          pool = pool.max((1 - dx * dx - dz * dz).max(0))
        }
        var edge = ((p.x.abs - 2.0).abs - 0.3).max(0) / (halfWidth - 0.3)
        return dim.call(p) * (1 + 1.5 * pool) * (1 - 0.6 * edge)
      }
      var zs = [-8, -2, 0, 2, 2.6, 3.1, 3.5, 3.9, 4.4, 5, 6, 7.5, 8.1, 8.6, 9, 9.4, 9.9, 10.5, 13, 17, end]
      var wood = Vec4.new(0.55, 0.52, 0.50, 1)
      boards.color = wood
      for (x in [-2.0, 2.0]) boards.sheet([x - halfWidth, x - 0.3, x - 0.1, x, x + 0.1, x + 0.3, x + halfWidth], zs, Fn.new {|a, b| Vec3.new(a, -0.04, b) }, Vec3.new(0, 1, 0))
      boards.bake = dim
      var spill = Neon.spill
      spill.paint = Fn.new {|p|
        var across = ((2.0 - p.x.abs) / 0.3).clamp(0, 1)
        var along = p.z < -5 || p.z > 2.5 ? 0 : (p.z.abs < 0.1 ? 1 : 0.5)
        return Vec4.new(1, 1, 1, 0.6 * across * along)
      }
      for (x in [-2.0, 2.0]) spill.sheet([x - 0.3, x - 0.1, x, x + 0.1, x + 0.3], [-8, -2, 0, 2, 2.6, 3.1], Fn.new {|a, b| Vec3.new(a, -0.038, b) }, Vec3.new(0, 1, 0))
      spill.paint = null
    }

    var varnish = Shape.new()
    var solid = Shape.new()
    solid.color = Vec4.new(0.45, 0.30, 0.16, 1)
    for (side in [-1, 1]) solid.side(side * halfWidth, -underDepth, 0, 0, end, side)

    for (side in [-1, 1]) {
      var inner = side * halfWidth
      var outer = side * outerX
      var wall = side * (outerX + wallWidth)
      var far = side * railX
      if (Materials.on) {
        Materials.gutter(solid, side, halfWidth, gutterWidth, gutterDepth, end)
        solid.color = Materials.gutterWall
      } else {
        solid.color = Vec4.new(0.16, 0.17, 0.2, 1)
        solid.bake = Fn.new {|p|
          var across = (p.x.abs - halfWidth) / gutterWidth
          return (0.45 + 0.75 * (1 - (across * 2 - 1).abs)) * (p.z < 14 ? 1 : 1 + (p.z - 14) * 0.12)
        }
        var gx = [Math.min(inner, outer), (inner + outer) / 2, Math.max(inner, outer)]
        solid.sheet(gx, [0, 6, 12, 15, 17.4, end], Fn.new {|x, z| Vec3.new(x, -gutterDepth, z) }, Vec3.new(0, 1, 0))
        solid.bake = null
      }
      solid.bake = Fn.new {|p| p.y < 0 ? 0.45 : 1.15 }
      solid.side(outer, -gutterDepth, 0.04, 0, end, -side)
      solid.bake = null
      if (Materials.on) {
        if (Materials.gutterStyle == 4) {
          Materials.rail(solid, side, outerX, outerX + 0.125, 0.04, -gutterDepth, wallStart)
        } else {
          Materials.chrome(solid, side, outerX, outerX + 0.014, 0.04, 0, wallStart)
          Materials.varnishTop(varnish, side, outerX + 0.014, railX, 0.04, 0, wallStart)
          Materials.varnishSide(varnish, far, side, -gutterDepth, 0.04, 0, wallStart)
        }
        Materials.varnishSide(varnish, outer, -side, 0.04, 0.35, wallStart, pitEnd)
        Materials.varnishSide(varnish, wall, side, -gutterDepth, 0.35, wallStart, pitEnd)
        varnish.uv = Fn.new {|p| Vec2.new(p.y * 0.9, 0.5) }
        varnish.color = Vec4.new(0.3, 0.25, 0.22, 1)
        varnish.front(Math.min(outer, wall), Math.max(outer, wall), -gutterDepth, 0.35, wallStart)
        Materials.chrome(solid, side, outerX, outerX + wallWidth, 0.35, wallStart, pitEnd)
      } else {
        solid.color = Vec4.new(0.55, 0.1, 0.12, 1)
        solid.top(Math.min(outer, far), Math.max(outer, far), 0, wallStart, 0.04)
        solid.bake = Fn.new {|p| p.y < 0 ? 0.45 : 1.0 }
        solid.side(far, -gutterDepth, 0.04, 0, wallStart, side)
        solid.bake = Fn.new {|p| p.y < 0.1 ? 0.5 : 1.35 }
        solid.side(outer, 0.04, 0.35, wallStart, pitEnd, -side)
        solid.bake = null
        solid.side(wall, -gutterDepth, 0.35, wallStart, pitEnd, side)
        solid.front(Math.min(outer, wall), Math.max(outer, wall), -gutterDepth, 0.35, wallStart)
        solid.top(Math.min(outer, wall), Math.max(outer, wall), wallStart, pitEnd, 0.35)
      }
    }

    solid.color = Vec4.new(0.006, 0.006, 0.008, 1)
    solid.top(-outerX, outerX, end, pitEnd, -pitDepth)
    solid.front(-halfWidth, halfWidth, -pitDepth, -underDepth, end)
    solid.front(-outerX, -halfWidth, -pitDepth, 0, end)
    solid.front(halfWidth, outerX, -pitDepth, 0, end)
    solid.paint = Fn.new {|p|
      var k = ((p.y + pitDepth) / (pitDepth + 0.55)).clamp(0, 1)
      return Vec4.new(0.004 + 0.075 * k * k, 0.004 + 0.07 * k * k, 0.006 + 0.09 * k * k, 1)
    }
    for (band in [[-pitDepth, -0.4], [-0.4, -0.15], [-0.15, 0.1], [0.1, 0.55]]) solid.front(-outerX, outerX, band[0], band[1], pitEnd)
    for (side in [-1, 1]) {
      for (band in [[-pitDepth, -0.35], [-0.35, 0]]) solid.side(side * outerX, band[0], band[1], end, pitEnd, -side)
    }
    solid.paint = null

    solid.color = Vec4.new(0.22, 0.09, 0.05, 1)
    solid.top(-halfWidth, halfWidth, -0.02, 0.02, 0.004)
    for (i in -3..3) {
      var x = i * 0.1355
      var z = 4.95 - i.abs * 0.16
      solid.tri(Vec3.new(x - 0.02, 0.004, z - 0.22), Vec3.new(x, 0.004, z + 0.06), Vec3.new(x + 0.02, 0.004, z - 0.22))
    }
    for (i in [-5, -4, -3, -2, -1, 1, 2, 3, 4, 5]) solid.top(i * 0.081 - 0.013, i * 0.081 + 0.013, 2.1, 2.16, 0.004)

    var wood = Wood.planks
    var glossy = floor.model(wood)
    if (high) glossy.tint = Vec4.new(1, 1, 1, reflectionAlpha)
    return {"floor": glossy, "boards": boards.model(wood), "solid": solid.model(), "varnish": Materials.on ? varnish.model(wood) : null}
  }
}
