import "phisics/plane" for Plane
import "phisics/wind" for Weather
import "phisics/particles" for Effects
import "scenery" for Scenery
import "tuning" for Tuning
import "daycycle" for Sky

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
    lighting_()
    _paper.facet()
    _redPaper.facet()
    _sky = Sky.update(0)
    Sky.apply(_sky)
    _scenery = Scenery.new()
    _cube = Model.cube(Vec3.new(0.7, 0.7, 0.7), Vec4.new(0.45, 0.85, 0.35, 1))
    Camera.setTarget(_planes[Multiplayer.playerId % 2], Vec3.new(0, 1.3, -4))
    Camera.fov = 48
  }

  update(dt) {
    if (!Scheduler.idle) {
      _loadFrames = (_loadFrames == null ? 0 : _loadFrames) + 1
      return
    }
    if (_loadFrames != null) {
      Engine.log("loaded %(Load.getProgressCount())/%(Load.getTotalCount()) jobs in %(_loadFrames) frames with %(Load.workers) workers")
      _loadFrames = null
    }
    var player = 0
    for (plane in _planes) {
      var before = (plane.distance / 100).floor
      plane.steer(player, dt)
      if ((plane.distance / 100).floor > before) Engine.log("player %(player + 1): %(before + 1)00 m, %(plane.crashes) crashes")
      player = player + 1
    }
  }

  lighting_() {
    Draw.light(Tuning.sunDirection(Game.time), Tuning.sunColor, Tuning.skyLight)
    Draw.bounce(Tuning.bounceLight)
  }

  sky_() {
    _sky = Sky.update(Game.time)
    Sky.apply(_sky)
  }

  loading_() {
    Draw.clear(Vec4.new(0.08, 0.12, 0.1, 1))
    Draw.fog(Vec3.new(0.08, 0.12, 0.1), 900, 1000)
    lighting_()
    Draw.camera_(Vec3.new(0, 0.4, -4.5), Vec3.zero, 45)
    Draw.model(_cube, Vec3.zero, Vec3.new(Game.time * 0.9, Game.time * 1.3, 0), Vec3.one)
    Draw.bar(Load.progress)
  }

  draw() {
    if (!Scheduler.idle) return loading_()
    sky_()
    _scenery.draw(_planes[Multiplayer.playerId % 2].position, _sky["fogEnd"] / Tuning.fogEnd)
    Draw.shadowActor(_paper, _planes[0], Tuning.planeShadow)
    Draw.shadowActor(_redPaper, _planes[1], Tuning.planeShadow)
    Draw.actor(_paper, _planes[0])
    Draw.actor(_redPaper, _planes[1])
    Draw.wind(_weather.at(Camera.position))
    Effects.draw(_effects)
    Draw.vignette(Tuning.vignette)
    Draw.hud()
  }

  save() {
    var state = []
    for (plane in _planes) state.add(plane.save())
    return state
  }

  load(state) {
    Scheduler.finish()
    for (i in 0..._planes.count) _planes[i].load(state[i])
  }
}

Game.capacity = 1024
Game.run(PaperPlane3D.new())
