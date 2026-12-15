import "tuning" for Tuning

class Scenery {
  construct new() {
    Terrain.set({"amplitude": Tuning.hillHeight, "wavelength": Tuning.hillLength, "seed": 5, "step": Tuning.groundSize / Tuning.groundCells})
    var pack = "assets/low_poly_tree_pack/scene.gltf"

    _park = Scatter.new(7)
    _park.cell = Tuning.treeCell
    _park.density = Tuning.treeDensity
    _park.layer = Layer.a
    _park.impostors = true
    _park.spacing = Tuning.treeSpacing
    _park.bands = Tuning.treeBands
    _park.tightness = Tuning.treeTightness
    _park.trunk = Tuning.trunkHeight
    _park.thin(Tuning.coreWidth, Tuning.coreKeep)
    _park.flat(Tuning.flatBand, Tuning.flatAngle)
    _park.shadows(Tuning.treeShadow, Tuning.treeShadowRange)
    _tasks = []
    var leaf = 0
    for (entry in [["Group6", 3], ["Componen12", 3], ["skp5771_1", 2], ["skp665F1", 1], ["skp3703_1", 1], ["skpC133_1", 1]]) {
      var color = Tuning.leafColors[leaf]
      leaf = leaf + 1
      _tasks.add(Fn.new {
        var tree = Model.load(pack, entry[0], Tuning.treeHeight)
        tree.paintBrown(Tuning.trunkColor)
        tree.paintLeaves(color)
        tree.facet()
        tree.shade(Tuning.treeShade)
        _park.add(tree, entry[1], Tuning.treeSizeMin, Tuning.treeSizeMax)
      })
    }
    _park.clearing(Vec3.zero, Tuning.treeClearance)
    _park.lods(0, Tuning.treeNear)

    _clouds = Scatter.new(11)
    _clouds.cell = Tuning.cloudCell
    _clouds.density = 0.8
    _clouds.altitude(75, 110)
    _clouds.shadows(Tuning.cloudShadow, Tuning.cloudShadowRange)
    for (name in ["NUVEM_0201", "NUVEM_02_1", "NUVEM_1_1", "NUVEM_2_1"]) {
      _tasks.add(Fn.new { _clouds.add(Model.load(pack, name, 6), 1, 1.5, 3.5) })
    }

    _rocks = Scatter.new(17)
    _rocks.cell = 22
    _rocks.density = 0.35
    _rocks.tilt = 0.5
    _rocks.layer = Layer.a
    _rocks.shadows(Tuning.treeShadow, Tuning.rockShadowRange)
    for (seed in [1, 2, 3]) {
      _rocks.add(Model.rock(1.2, 0.35, seed, Vec4.new(0.42, 0.41, 0.4, 1)), 1, 0.8, 2.6)
    }
    _rocks.clearing(Vec3.zero, Tuning.treeClearance)
    _rocks.lods(0, Tuning.rockNear)

    _ground = Model.grid(Tuning.groundCells, Tuning.groundCells, Tuning.groundSize, Tuning.groundSize, 0, 0, Vec4.new(0.3, 0.52, 0.26, 1), 1)
    _ground.shader = Shader.ground
    _total = _tasks.count
    _done = 0
  }

  ready { _done >= _total }
  progress { _total == 0 ? 1 : _done / _total }

  finish() {
    while (!ready) step()
  }

  step() {
    if (ready) return
    _tasks[_done].call()
    _done = _done + 1
  }

  draw(focus, reach) {
    var cut = Math.min(1, reach * 1.15)
    var step = Tuning.groundSize / Tuning.groundCells
    Draw.model(_ground, Vec3.new((focus.x / step).floor * step, 0, (focus.z / step).floor * step))
    _rocks.draw(Tuning.rockRange * cut, 0.4)
    _park.draw(Tuning.treeRange * cut, 0.4)
    _clouds.draw(Tuning.cloudRange)
  }
}
