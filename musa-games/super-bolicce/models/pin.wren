import "models/shape" for Shape
import "models/skins" for Skins

class Pin {
  static height { 0.381 }
  static radius { 0.0605 }
  static mass { 1.53 }
  static size { [0.121, 0.381, 0.121] }
  static rowDepth { 0.264 }
  static spacing { 0.3048 }
  static headZ { 18.288 }

  static spots {
    var list = []
    for (row in 0...4) {
      for (i in 0..row) list.add(Vec3.new((row / 2 - i) * spacing, height / 2, headZ + row * rowDepth))
    }
    return list
  }

  static build(high) { build(high, null) }

  static build(high, variant) {
    var worn = variant != null
    var inches = high ? [[0, 2.03], [0.75, 2.83], [2.25, 3.91], [3.4, 4.51], [4.5, 4.76], [5.9, 4.51], [7.25, 3.70], [8.6, 2.47], [9.4, 1.97], [9.9, 1.80], [10.35, 1.80], [10.8, 1.87], [11.7, 2.09], [12.6, 2.40], [13.5, 2.55], [14.2, 2.30], [14.65, 1.75], [14.9, 1.0], [15, 0]] : [[0, 2.03], [2.25, 3.91], [4.5, 4.76], [7.25, 3.70], [9.4, 1.97], [10.8, 1.87], [12.3, 2.34], [13.5, 2.55], [14.4, 2.10], [14.85, 1.20], [15, 0]]
    var stripes = high || worn ? [9.4, 10.35] : [9.4]
    if (worn && !high) inches = inches[0..4] + [[9.9, 1.80], [10.35, 1.80]] + inches[5..-1]
    var profile = [[-height / 2, 0]]
    for (p in inches) profile.add([p[0] * 0.0254 - height / 2, p[1] * 0.0127])
    var white = high ? Vec4.new(0.9, 0.88, 0.84, 1) : Vec4.new(1.0, 0.98, 0.93, 1)
    var red = Vec4.new(0.82, 0.05, 0.05, 1)
    if (worn) white = Skins.white(variant)
    var blue = worn ? Skins.blue(variant) : red
    if (worn) red = Skins.red(variant)
    var shape = Shape.new()
    shape.bake = Fn.new {|p| (0.55 + 0.45 * (p.y + height / 2) / 0.06).min(1) }
    if (worn) shape.wrap = height
    shape.revolve(profile, high ? 16 : 10, Fn.new {|i|
      if (i == 0 || !stripes.contains(inches[i - 1][0])) return white
      return inches[i - 1][0] == 9.4 ? blue : red
    })
    return worn ? shape.model(Skins.pin(variant)) : shape.model()
  }
}
