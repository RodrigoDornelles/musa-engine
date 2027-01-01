import "config/palette" for Palette
import "config/fonts" for Fonts
import "audio/bank" for Bank

class Ui {
  static white { Vec4.new(0.95, 0.93, 0.97, 1) }
  static dim { Vec4.new(0.62, 0.62, 0.68, 1) }
  static light { Vec4.new(0.82, 0.8, 0.86, 1) }
  static accent { Vec4.new(0.9, 0.35, 1.0, 1) }
  static panel { Vec4.new(0.02, 0.02, 0.035, 0.82) }

  static x_(value) { (Screen.width * value).floor }
  static y_(value) { (Screen.height * value).floor }
  static rect(x, y, width, height, color) { Draw.rect(x_(x), y_(y), x_(width), y_(height), color) }

  static font(size) { Fonts.get((Screen.height * size).floor.max(8)) }
  static text(text, x, y, size, color) { Draw.text(font(size), text, x_(x), y_(y), color) }

  static center(text, x, y, size, color) {
    var face = font(size)
    Draw.text(face, text, x_(x) - (face.width(text) / 2).floor, y_(y), color)
  }

  static right(text, x, y, size, color) {
    var face = font(size)
    Draw.text(face, text, x_(x) - face.width(text).floor, y_(y), color)
  }

  static button(label, x, y, width, height, focused) {
    var left = x - width / 2
    var edge = focused ? Palette.bright(Palette.current, 0.5) : Vec4.new(0.26, 0.26, 0.31, 1)
    var fill = focused ? Vec4.new(Palette.neon.x * 0.62, Palette.neon.y * 0.62, Palette.neon.z * 0.62, 0.96) : Vec4.new(0.05, 0.05, 0.07, 0.9)
    rect(left, y, width, height, edge)
    rect(left + 0.003, y + 0.005, width - 0.006, height - 0.01, fill)
    var size = height * 0.6
    var face = font(size)
    var top = y_(y) + ((y_(height) - face.lineHeight) / 2).floor
    Draw.text(face, label, x_(x) - (face.width(label) / 2).floor, top, focused ? white : dim)
  }

  static off(label, x, y, width, height, focused) {
    var left = x - width / 2
    rect(left, y, width, height, focused ? Vec4.new(0.62, 0.6, 0.68, 1) : Vec4.new(0.2, 0.2, 0.24, 1))
    rect(left + 0.003, y + 0.005, width - 0.006, height - 0.01, Vec4.new(0.05, 0.05, 0.07, 0.94))
    var face = font(height * 0.6)
    var top = y_(y) + ((y_(height) - face.lineHeight) / 2).floor
    Draw.text(face, label, x_(x) - (face.width(label) / 2).floor, top, Vec4.new(0.42, 0.4, 0.46, 1))
  }

  static veil(clock) {
    if (clock < 24) rect(0, 0, 1, 1, Vec4.new(0, 0, 0, 1 - clock / 24))
  }

  static hint(text) { center(text, 0.5, 0.892, 0.037, light) }

  static move(focus, count, step) {
    if (step == 0) return focus
    Bank.tick.play(100, 0, 1)
    return (focus + step + count) % count
  }
}
