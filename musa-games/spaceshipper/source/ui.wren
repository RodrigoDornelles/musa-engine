class Ui {
  static white { Vec4.new(0.95, 0.97, 1, 1) }
  static cyan { Vec4.new(0.47, 0.86, 1, 1) }
  static yellow { Vec4.new(1, 0.84, 0.35, 1) }
  static green { Vec4.new(0.47, 1, 0.59, 1) }
  static red { Vec4.new(1, 0.35, 0.35, 1) }
  static dim { Vec4.new(0.47, 0.55, 0.7, 1) }

  static unit { Screen.height / 720 }
  static font_(size) { Font.default((size * unit).floor.clamp(8, 128)) }
  static text(value, x, y, size, color) { Draw.text(font_(size), value, x * unit, y * unit, color) }
  static right(value, x, y, size, color) {
    var font = font_(size)
    Draw.text(font, value, Screen.width - x * unit - font.width(value), y * unit, color)
  }
  static center(value, y, size, color) {
    var font = font_(size)
    Draw.text(font, value, (Screen.width - font.width(value)) / 2, y * unit, color)
  }
}
