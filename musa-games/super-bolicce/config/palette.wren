class Palette {
  static neon { neon(1) }
  static neon(alpha) { Vec4.new(0.87, 0.02, 1.0, alpha) }

  static sides { 6 }

  static ball(side) {
    if (__balls == null) {
      __balls = [[0.62, 0.04, 0.72], [0.82, 0.8, 0.73], [0.78, 0.53, 0.07], [0.07, 0.24, 0.85], [0.04, 0.52, 0.22], [0.78, 0.05, 0.04]].map {|c| Vec4.new(c[0], c[1], c[2], 1) }.toList
    }
    return __balls[side % __balls.count]
  }

  static of(side) {
    var c = ball(side)
    var top = Math.max(c.x, Math.max(c.y, c.z))
    return Vec4.new(lift_(c.x / top), lift_(c.y / top), lift_(c.z / top), 1)
  }

  static lift_(v) { v + (1 - v) * 0.22 }

  static scale(side, k) {
    var c = of(side)
    return Vec4.new(c.x * k, c.y * k, c.z * k, 1)
  }
}
