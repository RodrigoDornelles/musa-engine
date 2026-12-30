import "source/tuning" for Tuning
import "source/ship" for Ship, Bullets
import "source/enemies" for Enemies
import "source/fx" for Fx
import "source/progress" for Progress
import "source/ui" for Ui
import "source/space" for Space
import "source/sfx" for Sfx
import "source/music" for Music

class GameplayScene is Scene {
  construct new() {
    super()
  }

  setup() {
    _progress = Progress.open()
    _ship = Ship.new()
    _bullets = Bullets.new()
    _enemies = Enemies.new()
    _fx = Fx.new()
    _ship.launch(_progress)
    _paused = false
    _dying = 0
    _dead = 0
    _tick = 0
    frame_()
  }

  world() { Space.world }

  frame_() {
    Camera.fov = Tuning.fov
    Camera.clearTarget()
    follow_()
  }

  follow_() {
    var z = _ship.position.z
    Camera.position = Tuning.camera + Vec3.new(_fx.shakeX, _fx.shakeY, z)
    Camera.lookAt(Tuning.look + Vec3.new(0, 0, z))
  }

  finish_() {
    var score = _enemies.score
    var earned = _progress.earn(score, _enemies.wave)
    Scene.goTo("scene/gameover.wren:GameOverScene", {"score": score, "wave": _enemies.wave, "earned": earned})
  }

  leave() { Sfx.quiet() }

  update(dt) {
    if (_paused) {
      if (Input.pressed(0, Button.b)) {
        Scene.goTo("scene/title.wren:TitleScene")
      } else if (Input.pressed(0, Button.start)) {
        _paused = false
      }
      return
    }
    if (_dying == 0 && Input.pressed(0, Button.start)) {
      _paused = true
      Sfx.quiet()
      Music.silence()
      return
    }
    play_(dt)
  }

  play_(dt) {
    _tick = _tick + 1
    Music.tick("play", dt)
    if (_dying == 0) {
      if (_ship.alive) {
        _ship.update(dt, 0, _enemies.wave)
        var shots = _ship.fire()
        if (shots.count > 0) Sfx.play("laser")
        for (shot in shots) _bullets.spawn(shot[0], shot[1], shot[2])
        effects_()
      }
      _bullets.update(dt)
      _enemies.update(dt, _ship, _bullets, _fx)
      if (_ship.fate == 1) {
        _dying = 1
        _dead = 0
        _fx.explode(_ship.position, true)
        Sfx.play("bang")
      } else if (_ship.fate == 2) {
        beginFinale_()
      }
    } else {
      dying_(dt)
      _bullets.update(dt)
      _enemies.update(dt, _ship, _bullets, _fx)
    }
    if (Sfx.loop("thrust", _dying == 0 && _ship.boosting)) Sfx.play("boost")
    Sfx.loop("fire", _dying != 2 && _ship.hitsLeft + _ship.hitsRight > 0)
    _fx.scroll = _ship.speed
    _fx.update(dt)
    follow_()
  }

  beginFinale_() {
    _dying = 2
    _dead = 0
    _ship.vanish()
    _fx.explode(_ship.position, true)
    Sfx.play("death")
  }

  dying_(dt) {
    _dead = _dead + dt
    if (_dying == 1) {
      _ship.spin(dt)
      if (_tick % 8 == 0) {
        _fx.explode(_ship.position, false)
        _fx.debris(_ship.position)
        _fx.smoke(_ship.position, 1)
      }
      if (_dead >= 0.67) {
        beginFinale_()
      }
    } else {
      _ship.drift(dt)
      var p = _ship.position
      if (_tick % 4 == 0) {
        _fx.explode(p + Vec3.new(Random.range(-0.6, 0.6), Random.range(-0.4, 0.4), 0), true)
        for (i in 0...5) _fx.debris(p)
      }
      if (_dead >= 0.5) finish_()
    }
  }

  effects_() {
    var tail = _ship.position - Vec3.new(0, 0, 1.1)
    if (_ship.boosting) _fx.boost(tail, 1)
    if (_tick % 3 == 0) _fx.boost(tail, 0)
    _fx.damage(_ship.position, _ship.hitsLeft, _ship.hitsRight)
  }

  draw() {
    _fx.anchor = _ship.position.z
    _fx.drawBackground()
    _enemies.draw()
    _bullets.draw()
    _ship.draw()
    _fx.drawParticles()
    Draw.vignette(0.6)
    hud_()
  }

  hud_() {
    Ui.text("SCORE %(_enemies.score)", 30, 20, 34, Ui.white)
    Ui.text("WAVE %(_enemies.wave)", 30, 62, 26, Ui.cyan)
    Ui.right("%(_progress.credits)c", 30, 20, 26, Ui.cyan)
    var health = _ship.lives / _ship.maxLives
    Ui.text("HULL  " + "|" * _ship.lives.max(0), 30, 660, 30, health > 0.5 ? Ui.green : (health > 0.25 ? Ui.yellow : Ui.red))
    var speed = Math.clamp((_ship.speed / Tuning.baseSpeed - 0.4) / 2.1, 0, 1)
    Ui.right("SPEED  " + "|" * (speed * 20).round, 30, 660, 30, _ship.boosting ? Ui.yellow : Ui.cyan)
    if (!_paused) return
    Ui.center("PAUSED", 290, 56, Ui.white)
    Ui.center("START  resume      B  quit", 370, 26, Ui.dim)
  }

  save() { [_paused ? 1 : 0, _ship.save(), _bullets.save(), _enemies.save(), _fx.save(), [_dying, _dead, _tick]] }

  load(state) {
    _progress = Progress.open()
    _paused = state[0] == 1
    _ship.equip(_progress)
    _ship.load(state[1])
    _bullets.load(state[2])
    _enemies.load(state[3])
    _fx.load(state[4])
    var extra = state[5]
    _dying = extra[0]
    _dead = extra[1]
    _tick = extra[2]
    frame_()
  }
}
