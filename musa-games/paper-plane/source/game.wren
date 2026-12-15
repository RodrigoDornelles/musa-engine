import "phisics/plane" for Plane
import "phisics/wind" for Weather
import "phisics/particles" for Effects
import "scenery" for Scenery
import "tuning" for Tuning

class PaperPlane3D is Game {
  construct new() {
    super()
    _weather = Weather.new()
    _effects = Effects.build(_weather.wind)
    _planes = [Plane.new(-3, _weather), Plane.new(3, _weather)]
    _paper = Model.mesh(
      [Vec3.new(0, 0, 1.4), Vec3.new(-0.9, 0.05, -0.8), Vec3.new(0.9, 0.05, -0.8), Vec3.new(0, -0.18, -0.8), Vec3.new(0, 0, -0.6)],
      [0, 1, 4, 0, 4, 2, 0, 3, 4],
      Vec4.new(0.97, 0.97, 0.92, 1)
    )
    _redPaper = Model.mesh(
      [Vec3.new(0, 0, 1.4), Vec3.new(-0.9, 0.05, -0.8), Vec3.new(0.9, 0.05, -0.8), Vec3.new(0, -0.18, -0.8), Vec3.new(0, 0, -0.6)],
      [0, 1, 4, 0, 4, 2, 0, 3, 4],
      Vec4.new(0.95, 0.45, 0.4, 1)
    )
    _scenery = Scenery.new()
    Camera.setTarget(_planes[Multiplayer.playerId % 2], Vec3.new(0, 2.2, -7))
    Camera.fov = 65
  }

  update(dt) {
    var player = 0
    for (plane in _planes) {
      var before = (plane.distance / 100).floor
      plane.steer(player, dt)
      if ((plane.distance / 100).floor > before) Engine.log("player %(player + 1): %(before + 1)00 m, %(plane.crashes) crashes")
      player = player + 1
    }
  }

  draw() {
    var sky = Vec4.new(0.55, 0.75, 0.95, 1)
    Draw.clear(sky)
    Draw.fog(Vec3.new(sky.x, sky.y, sky.z), Tuning.fogStart, Tuning.fogEnd)
    Draw.light(Vec3.new(-0.4, -1, -0.5), Vec3.new(0.85, 0.85, 0.8), Vec3.new(0.35, 0.38, 0.45))
    _scenery.draw(_planes[Multiplayer.playerId % 2].position)
    Draw.actor(_paper, _planes[0])
    Draw.actor(_redPaper, _planes[1])
    Draw.wind(_weather.at(Camera.position))
    Effects.draw(_effects)
  }

  save() {
    var state = []
    for (plane in _planes) state.add(plane.save())
    return state
  }

  load(state) {
    for (i in 0..._planes.count) _planes[i].load(state[i])
  }
}

Game.capacity = 1024
Game.run(PaperPlane3D.new())
