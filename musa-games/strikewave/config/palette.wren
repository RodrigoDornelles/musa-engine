class Palette {
  static current { __current == null ? 0 : __current }
  static current=(side) { __current = side }

  static colors { __colors }
  static colors=(list) { __colors = list }
  static slot(side) { __colors == null || side >= __colors.count ? side : __colors[side] }

  static glow(side) {
    if (__glows == null) {
      __glows = [[0.87, 0.02, 1.0], [0.0, 0.82, 1.0], [1.0, 0.56, 0.02], [0.04, 0.92, 0.36], [0.08, 0.24, 1.0], [1.0, 0.86, 0.02]].map {|c| Vec4.new(c[0], c[1], c[2], 1) }.toList
    }
    return __glows[slot(side) % __glows.count]
  }

  static neon { glow(current) }
  static neon(alpha) { Vec4.new(neon.x, neon.y, neon.z, alpha) }
  static bright(side, k) { Vec4.new(lift_(glow(side).x, k), lift_(glow(side).y, k), lift_(glow(side).z, k), 1) }

  static sides { 6 }

  static ball(side) { swatch(slot(side)) }

  static swatch(side) {
    if (__balls == null) {
      __balls = [[0.62, 0.04, 0.72], [0.02, 0.6, 0.75], [0.8, 0.42, 0.02], [0.03, 0.6, 0.24], [0.06, 0.18, 0.85], [0.82, 0.66, 0.02]].map {|c| Vec4.new(c[0], c[1], c[2], 1) }.toList
    }
    return __balls[side % __balls.count]
  }

  static of(side) {
    var c = ball(side)
    var top = Math.max(c.x, Math.max(c.y, c.z))
    return Vec4.new(lift_(c.x / top, 0.22), lift_(c.y / top, 0.22), lift_(c.z / top, 0.22), 1)
  }

  static lift_(v, k) { v + (1 - v) * k }

  static scale(side, k) {
    var c = of(side)
    return Vec4.new(c.x * k, c.y * k, c.z * k, 1)
  }
}
