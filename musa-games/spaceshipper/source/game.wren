import "tuning" for Tuning
import "ship" for Ship, Bullets
import "enemies" for Enemies
import "fx" for Fx
import "progress" for Progress
import "hangar" for Hangar
import "ui" for Ui

class Mode {
  static menu { 0 }
  static hangar { 1 }
  static play { 2 }
  static over { 3 }
  static pause { 4 }
}

class Spaceshipper is Game {
  construct new() {
    super()
    _progress = Progress.new()
    _hangar = Hangar.new()
    _ship = Ship.new()
    _bullets = Bullets.new()
    _enemies = Enemies.new()
    _fx = Fx.new()
    _mode = Mode.menu
    _dying = 0
    _dead = 0
    _choice = 0
    _clock = 0
    _tick = 0
    _score = 0
    Draw.light(Tuning.lightDirection, Tuning.lightColor, Tuning.ambient)
    Draw.bounce(Tuning.ambient)
    frame_()
  }

  frame_() {
    if (_mode == Mode.play || _mode == Mode.pause) {
      Camera.fov = Tuning.fov
      Camera.clearTarget()
      follow_()
    } else {
      Camera.fov = 50
      Camera.clearTarget()
      Camera.position = Vec3.new(0, 0.3, -11)
      Camera.lookAt(Vec3.zero)
    }
  }

  follow_() {
    var z = _ship.position.z
    Camera.position = Tuning.camera + Vec3.new(_fx.shakeX, _fx.shakeY, z)
    Camera.lookAt(Tuning.look + Vec3.new(0, 0, z))
  }

  go_(mode) {
    _mode = mode
    _choice = 0
    _clock = 0
    frame_()
  }

  launch_() {
    _ship.launch(_progress)
    _bullets.clear()
    _enemies = Enemies.new()
    _dying = 0
    _dead = 0
    _tick = 0
    go_(Mode.play)
  }

  finish_() {
    _score = _enemies.score
    _progress.earn(_score)
    go_(Mode.over)
  }

  confirm_() { Input.pressed(0, Button.a) }

  toggle_() {
    if (Input.pressed(0, Button.up) || Input.pressed(0, Button.down)) _choice = 1 - _choice
  }

  openHangar_() {
    _hangar.enter(_progress)
    go_(Mode.hangar)
  }

  update(dt) {
    _clock = _clock + dt
    if (_mode == Mode.play) {
      if (_dying == 0 && Input.pressed(0, Button.b)) {
        go_(Mode.pause)
        return
      }
      play_(dt)
      return
    }
    if (_mode == Mode.pause) {
      if (Input.pressed(0, Button.b)) {
        go_(Mode.menu)
      } else if (confirm_()) {
        go_(Mode.play)
      }
      return
    }
    _fx.scroll = 0.3
    _fx.update(dt)
    if (_mode == Mode.menu) {
      _hangar.tick(dt)
      toggle_()
      if (confirm_()) {
        if (_choice == 0) {
          launch_()
        } else {
          openHangar_()
        }
      }
    } else if (_mode == Mode.hangar) {
      var action = _hangar.update(dt, _progress)
      if (action == Hangar.launch) {
        launch_()
      } else if (action == Hangar.back) {
        go_(Mode.menu)
      }
    } else {
      _hangar.tick(dt)
      if (_clock > 0.8) {
        toggle_()
        if (Input.pressed(0, Button.b)) {
          openHangar_()
        } else if (confirm_()) {
          if (_choice == 0) {
            launch_()
          } else {
            openHangar_()
          }
        }
      }
    }
  }

  play_(dt) {
    _tick = _tick + 1
    if (_dying == 0) {
      if (_ship.alive) {
        _ship.update(dt, 0)
        for (shot in _ship.fire()) _bullets.spawn(shot[0], shot[1])
        effects_()
      }
      _bullets.update(dt)
      _enemies.update(dt, _ship, _bullets, _fx)
      if (_ship.fate == 1) {
        _dying = 1
        _dead = 0
        _fx.explode(_ship.position, true)
      } else if (_ship.fate == 2) {
        beginFinale_()
        _fx.explode(_ship.position, true)
      }
    } else {
      dying_(dt)
      _bullets.update(dt)
      _enemies.update(dt, _ship, _bullets, _fx)
    }
    _fx.scroll = _ship.speed
    _fx.update(dt)
    follow_()
  }

  beginFinale_() {
    _dying = 2
    _dead = 0
    _ship.vanish()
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
        _fx.explode(_ship.position, true)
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
    Draw.clear(Tuning.space)
    Draw.fog(Vec3.new(0.024, 0.031, 0.102), 120, 260)
    var flying = _mode == Mode.play || _mode == Mode.pause
    _fx.anchor = flying ? _ship.position.z : 0
    _fx.drawBackground()
    if (flying) {
      drawPlay_()
      if (_mode == Mode.pause) drawPause_()
    } else if (_mode == Mode.menu) {
      drawMenu_()
    } else if (_mode == Mode.hangar) {
      _hangar.draw(_progress)
    } else {
      drawOver_()
    }
    Draw.vignette(0.6)
  }

  drawPlay_() {
    _enemies.draw()
    _bullets.draw()
    _ship.draw()
    _fx.drawParticles()
    Ui.origin = Camera.position - Vec3.new(_fx.shakeX, _fx.shakeY, 0) + Vec3.new(0, 0, 4)
    Ui.hud(_ship.lives, _ship.maxLives, Math.clamp((_ship.speed - Tuning.baseSpeed * 0.4) / (Tuning.baseSpeed * 2.1), 0, 1), _ship.boosting)
    Ui.number(_enemies.score, -3.6, 2.4, 0.1, Vec4.new(1, 0.95, 0.6, 1))
    for (i in 0..._ship.maxLives) {
      var lit = i < _ship.lives
      Ui.block(3.2 - i * 0.3, 2.3, 0, Vec3.new(0.2, 0.2, 0.1), lit ? Vec4.new(0.4, 0.95, 0.5, 1) : Vec4.new(0.25, 0.1, 0.1, 1))
    }
    Ui.origin = Vec3.zero
  }

  drawChoice_(y) {
    var lit = Vec4.white
    var dim = Vec4.new(0.4, 0.42, 0.48, 1)
    Ui.arrow(-1.6, y, 0.3 * (_choice == 0 ? pulse_ : 0.8), _choice == 0 ? Hangar.green : Hangar.grey)
    for (i in 0...3) Ui.block(1.6 + (i - 1) * 0.35, y + 0.1 + i * 0.1, 0, Vec3.new(0.25, 0.3 + i * 0.25, 0.2), _choice == 1 ? Hangar.gold : Hangar.grey)
    Ui.frame(_choice == 0 ? -1.6 : 1.6, y + 0.1, 1.8, 1.6, 0.06, lit)
  }

  drawPause_() {
    Ui.origin = Camera.position + Vec3.new(0, 0, 4)
    Ui.block(-0.4, 0, 0, Vec3.new(0.3, 1.2, 0.1), Hangar.bright)
    Ui.block(0.4, 0, 0, Vec3.new(0.3, 1.2, 0.1), Hangar.bright)
    Ui.origin = Vec3.zero
  }

  pulse_ { 1 + Math.sin(_clock * 6) * 0.15 }

  drawMenu_() {
    _hangar.showcase(_progress, 0.8, 1.7)
    _fx.drawParticles()
    Ui.number(_progress.best, 0, -2.6, 0.16, Vec4.new(0.95, 0.97, 1, 1))
    Ui.block(-1.9, -2.0, 0, Vec3.new(0.3, 0.3, 0.15), Hangar.gold)
    Ui.block(1.9, -2.0, 0, Vec3.new(0.3, 0.3, 0.15), Hangar.gold)
    Ui.block(0, -2.0, 0, Vec3.new(0.4, 0.4, 0.15), Hangar.gold)
    drawChoice_(-4.2)
  }

  drawOver_() {
    _fx.drawParticles()
    var fresh = _score > 0 && _score >= _progress.best
    Ui.block(-3.6, 2.2, 0, Vec3.new(0.5, 0.5, 0.2), Hangar.gold)
    Ui.number(_score, 0, 2.6, 0.3, Vec4.white)
    Ui.number(_progress.credits, 0, -0.4, 0.14, Hangar.gold)
    Ui.block(-1.7, -0.7, 0, Vec3.new(0.3, 0.3, 0.15), Hangar.gold)
    Ui.number(_progress.best, 0, -1.9, 0.12, fresh ? Hangar.green : Vec4.new(0.6, 0.62, 0.7, 1))
    if (fresh) {
      for (i in -2..2) Ui.block(i * 0.55, -2.9 + (i.abs == 1 ? 0.15 : 0) * pulse_, 0, Vec3.new(0.25, 0.25, 0.15), Hangar.gold)
    }
    if (_clock > 0.8) drawChoice_(-4.2)
  }

  save() {
    return [_mode, _progress.save(), _hangar.save(), _ship.save(), _bullets.save(), _enemies.save(), _fx.save(), [_dying, _dead, _clock, _tick, _score, _choice]]
  }

  load(state) {
    _mode = state[0]
    _progress.load(state[1])
    _hangar.load(state[2])
    _ship.equip(_progress)
    _ship.load(state[3])
    _bullets.load(state[4])
    _enemies.load(state[5])
    _fx.load(state[6])
    var extra = state[7]
    _dying = extra[0]
    _dead = extra[1]
    _clock = extra[2]
    _tick = extra[3]
    _score = extra[4]
    _choice = extra[5]
    frame_()
  }
}

Game.capacity = 65536
Game.run(Spaceshipper.new())
