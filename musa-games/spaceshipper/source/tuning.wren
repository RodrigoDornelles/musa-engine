class Tuning {
  static boundsX { 6 }
  static boundsYLow { -2.4 }
  static boundsYHigh { 3.4 }
  static shipAccel { 0.16 }
  static baseSpeed { 0.85 }
  static maxBullets { 160 }
  static maxEnemies { 10 }
  static starCount { 56 }
  static camera { Vec3.new(0, 1.4, -9) }
  static look { Vec3.new(0, 0, 24) }
  static lightDirection { Vec3.new(0.35, -0.9, 0.28).normalized }
  static lightColor { Vec3.new(0.65, 0.65, 0.65) }
  static ambient { Vec3.new(0.4, 0.4, 0.4) }
  static glow { Vec4.new(1.5, 1.5, 1.5, 1) }
  static white { Vec4.new(2.5, 2.5, 2.5, 1) }
  static fov { 72 }
  static space { Vec4.new(0.024, 0.031, 0.102, 1) }
}
