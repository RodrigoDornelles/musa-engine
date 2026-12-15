import "tuning" for Tuning

class Scenery {
  construct new() {
    var pack = "assets/low_poly_tree_pack/scene.gltf"

    _park = Scatter.new(7)
    _park.cell = Tuning.treeCell
    _park.density = Tuning.treeDensity
    _park.layer = Layer.a
    for (entry in [["Group5", 3], ["Group4", 3], ["Group6", 3], ["Componen12", 3], ["Group27", 1.5], ["skp665F1", 1], ["skp3703_1", 1], ["skpC133_1", 1]]) {
      _park.add(Model.load(pack, entry[0], 10), entry[1], 1.0, 1.7)
    }
    _park.clearing(Vec3.zero, Tuning.treeClearance)

    _clouds = Scatter.new(11)
    _clouds.cell = Tuning.cloudCell
    _clouds.density = 0.8
    _clouds.altitude(34, 58)
    for (name in ["NUVEM_0201", "NUVEM_02_1", "NUVEM_1_1", "NUVEM_2_1"]) {
      _clouds.add(Model.load(pack, name, 6), 1, 1.5, 3.5)
    }

    _meadow = Scatter.new(13)
    _meadow.cell = Tuning.grassCell
    _meadow.density = 1
    _meadow.add(Model.meadow(Tuning.grassBlades, Tuning.grassCell, 0.35, 1.1, 3, Vec4.new(0.18, 0.4, 0.12, 1), Vec4.new(0.55, 0.75, 0.25, 1)), 1, 1, 1)

    _rocks = Scatter.new(17)
    _rocks.cell = 22
    _rocks.density = 0.35
    _rocks.layer = Layer.a
    for (seed in [1, 2, 3]) {
      _rocks.add(Model.rock(1.2, 0.35, seed, Vec4.new(0.42, 0.41, 0.4, 1)), 1, 0.8, 2.6)
    }
    _rocks.clearing(Vec3.zero, Tuning.treeClearance)

    _ground = Model.grid(2, 2, 2000, 2000, 0, 0, Vec4.white, 100)
    _ground.texture = Texture.checker(32, 16, Vec4.new(0.28, 0.5, 0.26, 1), Vec4.new(0.32, 0.56, 0.3, 1))
  }

  draw(focus) {
    Draw.model(_ground, Vec3.new((focus.x / 20).floor * 20, 0, (focus.z / 20).floor * 20))
    _meadow.draw(Tuning.grassRange, 0.3)
    _rocks.draw(Tuning.treeRange, 0.4)
    _park.draw(Tuning.treeRange, 0.4)
    _clouds.draw(Tuning.cloudRange)
  }
}
