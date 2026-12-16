import "entity/player" for Player, WhitePaper, RedPaper
import "physics/wind" for Weather
import "fx/particles" for Effects
import "world/scenery" for Scenery
import "config/tuning" for Tuning
import "world/daycycle" for Sky

class GameplayScene is Scene {
  construct new() {
    super()
    _weather = Weather.new()
    _planes = [Player.new(-3, _weather, WhitePaper), Player.new(3, _weather, RedPaper)]
  }

  setup() {
    _effects = Effects.build(_weather.wind)
    _scenery = Scenery.new()
    _cube = Model.cube(Vec3.new(0.7, 0.7, 0.7), Vec4.new(0.45, 0.85, 0.35, 1))
    Camera.setTarget(_planes[Multiplayer.playerId % 2], Vec3.new(0, 1.3, -4))
    Camera.fov = 48
  }

  world() {
    var sky = Sky.update(Game.time)
    var world = World.new()
    world.gravity = Vec3.new(0, Tuning.gravity, 0)
    world.sunDirection = sky["direction"]
    world.sunColor = sky["sun"]
    world.ambient = sky["ambient"]
    world.bounce = sky["bounce"]
    world.fogColor = sky["fogColor"]
    world.fogStart = sky["fogStart"]
    world.fogEnd = sky["fogEnd"]
    world.clear = sky["sky"]
    return world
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

  loading_() {
    Draw.clear(Vec4.new(0.08, 0.12, 0.1, 1))
    Draw.fog(Vec3.new(0.08, 0.12, 0.1), 900, 1000)
    Draw.light(Tuning.sunDirection(Game.time), Tuning.sunColor, Tuning.skyLight)
    Draw.bounce(Tuning.bounceLight)
    Draw.camera_(Vec3.new(0, 0.4, -4.5), Vec3.zero, 45)
    Draw.model(_cube, Vec3.zero, Vec3.new(Game.time * 0.9, Game.time * 1.3, 0), Vec3.one)
    Draw.bar(Load.progress)
  }

  draw() {
    if (!Scheduler.idle) return loading_()
    _scenery.draw(_planes[Multiplayer.playerId % 2].position, World.current.fogEnd / Tuning.fogEnd)
    for (plane in _planes) Draw.shadowActor(plane.model, plane, Tuning.planeShadow)
    for (plane in _planes) Draw.actor(plane.model, plane)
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

