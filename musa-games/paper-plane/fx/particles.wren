class Effects {
  static build(wind) {
    var streak = Shader.load("assets/shaders/streak.glsl").set("u_softness", 0.8)
    var dust = Vec4.new(0.85, 0.8, 0.65, 0.5)
    return [
      Particles.new({"wind": wind, "seed": 1, "count": 70, "box": Vec3.new(90, 22, 90), "velocity": Vec3.new(1.8, -0.4, 6), "spread": Vec3.new(1.5, 0.6, 2),
        "color": Vec4.new(0.45, 0.65, 0.2, 1), "size": 0.22, "tumble": 3, "spin": 2.5, "sway": 1.2}),
      Particles.new({"wind": wind, "seed": 2, "count": 26, "box": Vec3.new(110, 16, 110), "velocity": Vec3.new(0, 0, 38), "spread": Vec3.new(1.5, 0, 6),
        "color": Vec4.new(1, 1, 1, 0.55), "size": 0.07, "stretch": 0.12, "shader": streak}),
      Particles.new({"wind": wind, "seed": 3, "perVortex": 56, "range": 150, "color": Vec4.new(0.55, 0.42, 0.22, 1), "size": 0.2, "tumble": 3, "sizeSpread": 0.5}),
      Particles.new({"wind": wind, "seed": 4, "perVortex": 22, "range": 150, "color": dust, "size": 0.09, "stretch": 0.09, "spinRate": 3.5, "shader": streak})
    ]
  }

  static draw(effects) { effects.each {|effect| effect.draw(Game.time) } }
}
