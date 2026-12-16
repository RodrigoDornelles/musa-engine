import "config/tuning" for Tuning
import "entity/tree" for Tree
import "entity/cloud" for Cloud
import "entity/rock" for Rock

class Scenery {
  construct new() {
    Terrain.set({"amplitude": Tuning.hillHeight, "wavelength": Tuning.hillLength, "seed": 5, "step": Tuning.groundSize / Tuning.groundCells})
    _park = Tree.scatter()
    _clouds = Cloud.scatter()
    _rocks = Rock.scatter()
    _ground = Model.grid(Tuning.groundCells, Tuning.groundCells, Tuning.groundSize, Tuning.groundSize, 0, 0, Vec4.new(0.3, 0.52, 0.26, 1), 1)
    _ground.shader = Shader.ground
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
