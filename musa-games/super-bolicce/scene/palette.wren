import "models/ball" for Ball

class Palette {
  static of(side) {
    var c = Ball.color(side)
    var top = Math.max(c.x, Math.max(c.y, c.z))
    return Vec4.new(lift_(c.x / top), lift_(c.y / top), lift_(c.z / top), 1)
  }

  static lift_(v) { v + (1 - v) * 0.22 }

  static scale(side, k) {
    var c = of(side)
    return Vec4.new(c.x * k, c.y * k, c.z * k, 1)
  }
}
