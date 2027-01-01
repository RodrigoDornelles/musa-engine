import "audio/bank" for Bank

class BolicceAudio {
  static setup() {
    for (limit in [["pins", 6], ["crash", 3], ["roll", 1], ["fx", 3], ["ui", 1], ["room", 1]]) {
      Audio.setChannel(limit[0], "limit", limit[1])
    }
    for (mix in [["pins", 39], ["crash", 57], ["roll", 50], ["fx", 32], ["ui", 50], ["room", 6]]) Audio.setChannel(mix[0], "volume", mix[1])
    __now = 0
    __last = null
    __thrown = false
    __throws = 0
    rack_()
    Bank.roll.play(0)
    Bank.room.play()
    duck_(127)
  }

  static ambient(on) { Audio.setChannel("room", "volume", on ? 6 : 0) }

  static pan_(x) { (x * 1.2).clamp(-0.7, 0.7) }

  static rack_() {
    __done = false
    __crash = -99
    __pace = 0
    __force = 0
    __hits = 0
    __hitAt = -99
    __hitSpeed = 0
    __heard = List.filled(64, -99)
    __down = List.filled(64, false)
    __count = 0
    __few = null
    __strike = -99
  }

  static update(ballSpeed) {
    __now = __now + 1
    var after = __now - __crash
    if (__crash >= 0) restore_(after)
    if (__crash < 0 && ballSpeed > 1) __pace = ballSpeed
    var amount = (ballSpeed / 9).clamp(0, 1)
    var gain = __crash >= 0 && after < 60 ? 0.35 : 1
    if (amount < 0.02) gain = 0
    Bank.roll.adjust(gain * (35 + 65 * amount), 0, 0.75 + 0.45 * amount)
  }

  static duck_(level) {
    var out = []
    for (channel in [0, 1, 2, 3, 4, 5, 6, 7, 8, 10]) out.add("Control_c, %(channel), 11, %(level)")
    Audio.midi(out.join("\n"))
  }

  static restore_(after) {
    if (after == 40) duck_(95)
    if (after == 50) duck_(110)
    if (after == 60) duck_(127)
  }

  static quiet() { update(0) }

  static pinHit(speed, x, pin, other) {
    if (__done || speed < 0.45) return
    if (other == null && __crash < 0 && speed > 1) {
      impact_(speed, x, pin)
      return
    }
    if (__crash >= 0 && __now - __crash < 45) gather_(x, pin, other)
    knock_(speed, x, pin, other, 1)
  }

  static woodHit(speed, x, pin) {
    if (speed < 0.8) return
    knock_(speed * 0.6, x, pin, null, 0.9)
  }

  static impact_(speed, x, pin) {
    __crash = __now
    __force = ((__pace.max(speed) - 4.5) / 4.5).clamp(0, 1)
    duck_(70)
    gather_(x, pin, null)
    __hitAt = __now
    __hitSpeed = speed
    __heard[pin % 64] = __now
    Bank.knocks[(__throws + pin) % Bank.knocks.count].play(40 + 60 * __force, pan_(x), 0.92)
  }

  static gather_(x, pin, other) {
    mark_(pin)
    if (other != null) mark_(other)
    if (__strike >= 0) return
    if (__count >= 6) {
      __strike = __now
      if (__few != null) __few.adjust(30 + 20 * __force, pan_(x) * 0.5)
      var set = __force < 0.5 ? Bank.softStrikes : Bank.strikes
      set[[0, 1, 0, 2][__throws % 4]].play(40 + 60 * __force, pan_(x) * 0.25, 0.98 + (__throws % 3) * 0.02)
    } else if (__count >= 3 && __few == null) {
      __few = Bank.few[__throws % Bank.few.count]
      __few.play(40 + 60 * __force, pan_(x) * 0.5, 0.97 + (__throws % 4) * 0.02)
    }
  }

  static mark_(pin) {
    if (__down[pin % 64]) return
    __down[pin % 64] = true
    __count = __count + 1
  }

  static knock_(speed, x, pin, other, pitch) {
    if (__done || speed < 0.45) return
    var busy = __strike >= 0 && __now - __strike < 50
    if (__hits >= 14 || (busy && speed < 3)) return
    if (__now - __hitAt < 4 && speed < __hitSpeed * 1.4) return
    if (recent_(pin) && (other == null || recent_(other))) return
    __heard[pin % 64] = __now
    if (other != null) __heard[other % 64] = __now
    __hits = __hits + 1
    __hitAt = __now
    __hitSpeed = speed
    var volume = (speed / 4.5).clamp(0, 1).pow(0.7) * (busy ? 60 : 100)
    Bank.knocks[(pin + __hits * 3) % Bank.knocks.count].play(volume, pan_(x), pitch + (__hits * 7 % 5 - 2) * 0.025)
  }

  static recent_(pin) { __now - __heard[pin % 64] < 10 }

  static ballDrop(speed) {
    if (speed < 0.3) return
    if (__crash >= 0 || __hits > 0) __throws = __throws + 1
    rack_()
    duck_(127)
    __thrown = true
    Bank.drop.play((speed / 3).clamp(0.35, 1) * 100)
  }

  static gutter() { gutter(0) }
  static gutter(x) { Bank.gutter.play(100, pan_(x)) }
  static pit() { pit(0) }
  static pit(x) { Bank.pit.play(100, pan_(x)) }
  static machine() {
    __thrown = false
    Bank.machine.play()
  }

  static score(pins) { Bank.score.play(100, 0, 0.9 + pins * 0.03) }
  static strike() { __done = true }
  static spare() { __done = true }
  static gameOver() { __done = true }
  static miss() {
    __done = true
    Bank.miss.play()
  }
  static bar(value) {
    if (__thrown) machine()
    var jumped = __last != null && (value - __last).abs > 0.1
    __last = value
    if (jumped) Bank.tick.play(100, 0, 0.9 + value.clamp(0, 1) * 0.3)
  }
  static confirm() {
    __last = null
    Bank.confirm.play()
  }
  static cancel() {
    __last = null
    Bank.cancel.play()
  }
}
