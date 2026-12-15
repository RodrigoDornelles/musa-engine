class Ui {
  static glyphs { [0x7B6F, 0x2C97, 0x73E7, 0x73CF, 0x5BC9, 0x79CF, 0x79EF, 0x7249, 0x7BEF, 0x7BCF] }

  static cube {
    if (__cube == null) __cube = Model.cube(Vec3.new(0.5, 0.5, 0.5))
    return __cube
  }

  static origin { __origin == null ? Vec3.zero : __origin }
  static origin=(value) { __origin = value }
  static point(x, y, z) { origin + Vec3.new(-x, y, z) }

  static block(x, y, z, size, color) { block(x, y, z, size, Vec3.zero, color) }

  static block(x, y, z, size, rotation, color) {
    var model = cube
    model.tint = color
    Draw.model(model, point(x, y, z), rotation, size)
  }

  static model(model, x, y, z, rotation, size, tint) {
    model.tint = tint
    Draw.model(model, point(x, y, z), rotation, size)
    model.tint = Vec4.white
  }

  static digits(value) { value.floor.toString.bytes.map {|b| b - 48 }.toList }

  static width(value, size) { (digits(value).count * 4 - 1) * size }

  static number(value, x, y, size, color) {
    var list = digits(value)
    var left = x - (list.count * 4 - 1) * size / 2
    var cell = Vec3.new(size, size, size * 0.5)
    for (d in 0...list.count) {
      var bits = glyphs[list[d]]
      for (row in 0...5) {
        for (col in 0...3) {
          if ((bits >> (14 - (row * 3 + col)) & 1) == 0) continue
          block(left + (d * 4 + col) * size, y - row * size, 0, cell, color)
        }
      }
    }
  }

  static frame(x, y, w, h, thick, color) {
    block(x, y + h / 2, 0, Vec3.new(w, thick, thick), color)
    block(x, y - h / 2, 0, Vec3.new(w, thick, thick), color)
    block(x - w / 2, y, 0, Vec3.new(thick, h, thick), color)
    block(x + w / 2, y, 0, Vec3.new(thick, h, thick), color)
  }

  static arrow(x, y, size, color) {
    for (row in 0...3) {
      for (col in -(2 - row)..(2 - row)) block(x + col * size, y + row * size, 0, Vec3.new(size, size, size * 0.5), color)
    }
  }

  static bar(x, y, width, fraction, color) {
    block(x, y, 0.05, Vec3.new(width, 0.2, 0.05), Vec4.new(0.12, 0.16, 0.24, 1))
    var w = width * Math.clamp(fraction, 0, 1)
    if (w > 0.01) block(x - (width - w) / 2, y, 0, Vec3.new(w, 0.2, 0.08), color)
  }

  static hud(lives, maxLives, speed, boosting) {
    var frac = lives / maxLives
    var health = frac > 0.5 ? Vec4.new(0.47, 1, 0.59, 1) : (frac > 0.25 ? Vec4.new(1, 0.84, 0.35, 1) : Vec4.new(1, 0.35, 0.35, 1))
    bar(3.6, -2.45, 2.2, frac, health)
    bar(-3.6, -2.45, 2.2, speed, boosting ? Vec4.new(1, 0.84, 0.35, 1) : Vec4.new(0.47, 0.86, 1, 1))
  }
}
