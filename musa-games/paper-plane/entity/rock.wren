import "config/tuning" for Tuning

class Rock {
  static scatter() {
    var rocks = Scatter.new(17)
    rocks.cell = 22
    rocks.density = 0.35
    rocks.tilt = 0.5
    rocks.layer = Layer.a
    rocks.shadows(Tuning.treeShadow, Tuning.rockShadowRange)
    for (seed in [1, 2, 3]) {
      rocks.add(Model.rock(1.2, 0.35, seed, Vec4.new(0.42, 0.41, 0.4, 1)), 1, 0.8, 2.6)
    }
    rocks.clearing(Vec3.zero, Tuning.treeClearance)
    rocks.lods(0, Tuning.rockNear)
    return rocks
  }
}
