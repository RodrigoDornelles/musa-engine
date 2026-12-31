import "logic/match" for Turn
import "logic/score" for Score

class Music {
  static setup() {
    __need = {"down": 8, "spare": 8, "strike": 8, "combo2": 16, "combo3": 16}
    __fills = {}
    fills_()
    library_()
    __voices = voiceTable_("menu")
    __cells = []
    for (lane in 0...6) __cells.add(List.filled(32, null))
    __seed = 1
    __matches = 0
    __count = 0
    __style = "menu"
    __base = "normal"
    __heat = 35
    __sad = 0
    __combo = 0
    __menu = true
    __gains = targets_()
    __tempo = 9.375
    __fill = null
    __pending = null
    __left = 0
    __length = 0
    __step = 0
    __wait = 0
    __rest = 0
    __late = []
    __time = 0
    __last = -1
    __scene = null
    __cue = null
    __total = 0
    __peak = null
    __guttered = false
    __volume = null
    __paused = false
    __variation = 0
    __ring = 0
    __boost = 0
    __gesture = []
    __out = []
  }

  static heat { __heat }
  static level { "%(__style) sad=%(__sad) combo=%(__combo) heat=%(__heat) bpm=%((900 / __tempo).round) boost=%(__boost) camadas=%(__gains.map {|g| (g * 9).round }.join(""))" }

  static menu() {
    if (__scene == "menu") return
    __scene = "menu"
    reset_()
    __menu = true
    __count = 0
    __paused = false
  }

  static start() {
    __scene = "game"
    __paused = false
    reset_()
    shuffle_()
  }

  static seed(value) {
    __seed = value % 65537
    match_()
  }

  static shuffle_() {
    __matches = __matches + 1
    __seed = (__time * 7 + __matches * 131) % 65537
    match_()
  }

  static match_() {
    __count = 0
    __variation = 0
  }

  static rand_(n) {
    __seed = (__seed * 75 + 74) % 65537
    return __seed % n
  }

  static reset_() {
    __menu = false
    __heat = 35
    __sad = 0
    __combo = 0
    __base = "normal"
    __pending = null
    __cue = null
    __total = 0
    __peak = null
    __guttered = false
    __ring = 0
    __boost = 0
  }

  static paused(value) { __paused = value }

  static warm_(delta) { __heat = (__heat + delta).clamp(0, 100) }

  static follow_(match) {
    var total = 0
    for (rolls in match.allRolls) total = total + rolls.count
    if (total == 0 && __total > 0) {
      reset_()
      shuffle_()
    }
    __total = total
    if (match.state == Turn.rolling) {
      if (match.gutter != 0 && !__guttered) {
        __guttered = true
        warm_(-15)
        __sad = 2
      }
    } else if (match.state == Turn.scoring) {
      if (__cue == total) return
      __cue = total
      var kind = match.result
      gesture_(__guttered && kind != "strike" && kind != "spare" ? "gutter" : kind)
      if (!__guttered || kind == "strike" || kind == "spare") {
        result(kind, Score.streak(match.rolls(match.player)), match.player)
      } else {
        __boost = 0
        if (__combo > 0) leave_()
      }
      settle_()
    } else if (match.state == Turn.over) {
      if (__cue == "over") return
      __cue = "over"
      __sad = 0
      __base = "normal"
      __pending = "combo2"
      gesture_("spare")
    } else if (match.state == Turn.prepare || match.aiming) {
      __guttered = false
    }
  }

  static leave_() {
    __combo = 0
    __pending = "down"
  }

  static settle_() {
    var base = __sad > 0 ? "error" : "normal"
    if (base == __base) return
    __base = base
    if (__pending == null) __pending = "down"
  }

  static want_() { __menu ? "menu" : __base }

  static result(kind, streak, player) {
    if (kind == "strike") {
      warm_(18)
      __sad = 0
      __combo = streak.clamp(1, 3)
      __peak = player
      __pending = __combo == 1 ? "strike" : (__combo == 2 ? "combo2" : "combo3")
      __boost = 2
    } else if (kind == "spare") {
      __heat = (__heat + 12).clamp(50, 100)
      __sad = 0
      __combo = 0
      __pending = "spare"
      __boost = (__boost + 1).min(2)
    } else if (kind == "miss") {
      warm_(-15)
      __sad = __sad.max(1)
      __boost = 0
      if (__combo > 0) leave_()
    } else {
      var pins = Num.fromString(kind)
      warm_(pins >= 7 ? 6 : (pins >= 4 ? 0 : -6))
      if (pins >= 7) __sad = 0
      if (pins >= 4) {
        __combo = 0
      } else {
        __boost = (__boost - 1).max(0)
        if (__combo > 0) leave_()
      }
    }
  }


  static targets_() {
    if (__sad == 2) return [1, 0.8, 0.6, 0, 0, 0, 0, 0]
    if (__sad == 1) return [1, 1, 1, 0.8, 0.75, 0, 1, 0]
    if (__menu) return [1, 1, 1, 1, 1, 1, 0, 0]
    var hot = __heat >= 45 || __boost > 0
    var arp = hot ? 1 : (__heat >= 25 ? 0.8 : 0.6)
    var lead = __heat >= 60 || __boost > 0 ? 1 : 0.85
    var guitar = __boost > 1 ? 1 : (__boost == 1 ? 0.8 : (__heat >= 80 ? 0.6 : 0))
    var brass = __boost > 1 ? 1 : (__boost == 1 ? 0.7 : 0)
    return [1, 1, 1, arp, lead, hot ? 1 : 0, guitar, brass]
  }

  static later_(delay, message) { __gesture.add([delay + 1, message]) }

  static tone_(delay, channel, key, velocity, length) {
    later_(delay, "Note_on_c, %(channel), %(key), %(velocity.round.min(127))")
    later_(delay + length, "Note_off_c, %(channel), %(key), 0")
  }

  static hit_(delay, key, velocity) { later_(delay, "Note_on_c, 9, %(key), %(velocity)") }

  static stab_(delay, chord, lift, length, velocity) {
    for (pitch in chord) tone_(delay, 11, pitch + lift, velocity, length)
  }

  static fall_(delay, key, length) {
    later_(delay, "Pitch_bend_c, 14, 8192\nNote_on_c, 14, %(key), 120")
    for (i in 1..(length / 3).floor) later_(delay + i * 3, "Pitch_bend_c, 14, %((8192 - 8192 * i / (length / 3).floor).round)")
    later_(delay + length + 6, "Note_off_c, 14, %(key), 0")
  }

  static gesture_(kind) {
    var bar = __harmony[__style][__count % 4]
    var chord = bar[1]
    var ladder = chord + chord.map {|p| p + 12 }.toList + chord.map {|p| p + 24 }.toList
    __gesture.clear()
    var head = []
    for (voice in [[11, 62, 92, 64], [12, 55, 100, 64], [13, 81, 74, 80], [14, 81, 96, 56], [15, 118, 127, 64]]) {
      head.add("Control_c, %(voice[0]), 123, 0\nProgram_c, %(voice[0]), %(voice[1])\nControl_c, %(voice[0]), 7, %(voice[2])\nControl_c, %(voice[0]), 10, %(voice[3])\nControl_c, %(voice[0]), 91, 110")
    }
    head.add("Control_c, 14, 101, 0\nControl_c, 14, 100, 0\nControl_c, 14, 6, 12\nControl_c, 9, 7, 127")
    later_(0, head.join("\n"))
    if (kind == "strike") {
      tone_(0, 12, chord[0], 127, 30)
      tone_(0, 12, chord[0] + 12, 127, 30)
      stab_(0, chord, 0, 14, 118)
      hit_(0, 36, 127)
      hit_(0, 39, 127)
      tone_(0, 15, 45, 127, 20)
      for (i in 0...12) tone_(8 + i * 4, 13, ladder[i], 86 + i * 3, 4)
      stab_(24, chord, 0, 8, 110)
      stab_(40, chord, 12, 8, 118)
      stab_(80, chord, 12, 48, 118)
      tone_(80, 12, chord[0] + 12, 127, 40)
      hit_(80, 36, 120)
      hit_(80, 39, 120)
    } else if (kind == "spare") {
      stab_(0, chord, 0, 12, 108)
      tone_(0, 12, chord[0] + 12, 104, 20)
      hit_(0, 36, 116)
      for (i in 0...6) tone_(8 + i * 5, 13, ladder[i + 2], 86 + i * 5, 5)
      stab_(40, chord, 12, 24, 100)
      hit_(40, 39, 112)
    } else if (kind == "gutter") {
      fall_(0, chord[0] + 12, 40)
      fall_(48, chord[0], 48)
      tone_(0, 15, 48, 127, 20)
      tone_(48, 15, 36, 127, 30)
      hit_(0, 41, 110)
    } else if (kind == "miss") {
      fall_(0, chord[2] + 12, 45)
      tone_(0, 15, 50, 120, 16)
      tone_(20, 15, 43, 120, 24)
    } else {
      var pins = Num.fromString(kind)
      for (i in 0...pins) tone_(i * 5, 13, ladder[i], pins >= 7 ? 104 : 80, 5)
      if (pins >= 7) stab_(pins * 5, chord, 12, 12, 96)
    }
  }

  static tick() { tick(null) }
  static tick(match) {
    var now = (Game.time * 60).round
    if (now <= __last && __last - now < 120) return
    __last = now
    if (match != null) follow_(match)
    __time = __time + 1
    var out = __out
    out.clear()
    if (__time % 3 == 0) wow_(out)
    for (entry in __gesture) {
      entry[0] = entry[0] - 1
      if (entry[0] == 0) out.add(entry[1])
    }
    if (__gesture.count > 0) __gesture = __gesture.where {|entry| entry[0] > 0 }.toList
    for (entry in __late) {
      entry[0] = entry[0] - 1
      if (entry[0] == 0) out.add(entry[1])
    }
    while (__late.count > 0 && __late[0][0] <= 0) __late.removeAt(0)
    if (__wait > 0) {
      __wait = __wait - 1
    } else {
      step_(out)
    }
    if (out.count > 0) Audio.midi(out.join("\n"))
  }

  static volume_() {
    var value = (__style == "menu" ? 64 : 56) * (__paused ? 0.5 : 1)
    if (__volume == value) return
    __volume = value
    Audio.setChannel("midi", "volume", value)
  }

  static wow_(out) {
    var seconds = __time / 60
    var drift = 10 * (0.7 * (3.4558 * seconds).sin + 0.3 * (1.4451 * seconds + 1).sin) + 2.5 * (34.5575 * seconds).sin
    for (voice in voices_) {
      out.add("Pitch_bend_c, %(voice[0]), %((8192 + (voice[6] + drift * voice[7]) * 40.96).round)")
    }
  }

  static tempoOf_(style) { style == "menu" ? 9.375 : (style == "error" ? 900 / 92 : 900 / 84) }

  static voiceTable_(style) {
    var metal = [[4, 84, 56, 60, 110, 90, -10, 1], [5, 98, 58, 108, 127, 90, 8, 1], [8, 14, 72, 76, 127, 60, 6, 0.5]]
    var table
    if (style == "menu") {
      table = [[0, 38, 100, 64, 20, 20, -8, 0.3], [1, 90, 56, 28, 120, 127, -14, 0.8], [2, 89, 56, 100, 120, 127, 8, 0.8], [3, 84, 56, 92, 90, 80, -8, 0.6]] + metal + [[6, 29, 47, 40, 70, 50, 0, 0.5]]
    } else if (style == "normal") {
      table = [[0, 38, 96, 64, 20, 20, -8, 0.3], [1, 90, 66, 24, 127, 127, -14, 0.9], [2, 95, 70, 104, 127, 127, 10, 0.9], [3, 81, 40, 94, 110, 110, -8, 0.5]] + metal + [[6, 29, 47, 40, 90, 50, 0, 0.5]]
    } else {
      table = [[0, 38, 92, 64, 15, 10, -6, 0.2], [1, 90, 58, 28, 127, 127, -14, 0.8], [2, 89, 54, 100, 127, 127, 8, 0.8], [3, 81, 46, 88, 100, 90, -8, 0.6]] + metal + [[6, 39, 58, 64, 15, 30, 6, 0.2]]
    }
    return [table[0], table[1], table[2], table[3], table[4], table[5], table[7], table[6]]
  }

  static voices_ { __voices }

  static mix_(out, channel) {
    if (channel == 7) {
      out.add("Control_c, 10, 7, %((62 * __gains[7]).round)")
      return
    }
    out.add("Control_c, %(channel), 7, %((voices_[channel][2] * __gains[channel]).round)")
    if (channel == 4) out.add("Control_c, 8, 7, %((voices_[7][2] * __gains[4]).round)")
  }
  static fade_(out) {
    var targets = targets_()
    for (channel in 0..7) {
      var from = __gains[channel]
      var to = targets[channel]
      if (from == to) continue
      __gains[channel] = to > from ? (from + 1 / 32).min(to) : (from - 1 / 12).max(to)
      mix_(out, channel)
    }
  }

  static step_(out) {
    var landed = null
    if (__step == 0) {
      if (__fill != null && __left <= 0) {
        landed = __fill
        __fill = null
        __style = want_()
        __count = 0
        __gains = targets_()
        __tempo = tempoOf_(__style)
        __ring = {"down": 0, "spare": 2, "strike": 3, "combo2": 4, "combo3": 5}[landed]
      } else if (__fill == null && __pending == null && __style != want_()) {
        __style = want_()
        __count = 0
        __tempo = tempoOf_(__style)
      }
      __voices = voiceTable_(__style)
      volume_()
      bar_()
      out.add(heads_())
      for (channel in 0..7) mix_(out, channel)
    }
    if (__pending != null) begin_(out)
    var celebrating = __fill != null || __pending != null
    if (!celebrating) fade_(out)
    for (lane in 0...3) emit_(out, __cells[lane][__step], lane)
    var filling = __fill != null && __left <= __length
    if (filling) {
      fill_(out)
    } else {
      for (lane in 0...3) emit_(out, __cells[lane + 3][__step], lane)
    }
    if (landed != null) {
      out.add("Note_off_c, 7, 60, 0")
      out.add("Note_on_c, 9, 36, %(landed == "down" ? 80 : 112)")
      if (landed != "down") out.add("Note_on_c, 9, 39, 112")
      if (landed == "strike" || landed == "combo3") out.add("Note_on_c, 9, 49, 80")
    }
    var ticks = __tempo
    if (filling) {
      ticks = __tempo + (tempoOf_(want_()) - __tempo) * (1 - __left / __length)
    } else if (!celebrating) {
      __tempo = __tempo + (tempoOf_(__style) - __tempo).clamp(-0.06, 0.06)
    }
    var length = ticks + __rest
    __wait = length.floor - 1
    __rest = length - length.floor
    if (__fill != null) __left = __left - 1
    __step = __step + 1
    if (__step == 16) {
      __step = 0
      __count = __count + 1
    }
  }

  static emit_(out, line, lag) {
    if (line == null) return
    if (lag == 0) {
      out.add(line)
    } else {
      var at = __late.count
      while (at > 0 && __late[at - 1][0] > lag) at = at - 1
      __late.insert(at, [lag, line])
    }
  }

  static begin_(out) {
    var kind = __pending
    if (__step % 4 != 0) return
    __pending = null
    __fill = kind
    var need = want_() != __style ? 16 : __need[kind]
    var rest = 16 - __step
    __left = rest < need ? rest + 16 : rest
    __length = need
    if (kind != "down") out.add("Control_c, 9, 7, 127")
  }

  static fill_(out) {
    var index = 16 - __left
    var line = __fills[__fill][index]
    if (line != null) out.add(line)
    if (__left == 6 && __fill != "down") out.add("Program_c, 7, 119\nControl_c, 7, 7, 100\nControl_c, 7, 91, 100\nNote_on_c, 7, 60, 127")
    if (__length == 16 && __need[__fill] < 16) {
      if (index % 3 == 0) out.add("Note_on_c, 9, 36, 108\nNote_on_c, 9, 37, 112")
      if (index < 8 && index % 2 == 0) out.add("Note_on_c, 9, 46, %(70 + index * 7)")
      if (__fill != "down" && index % 6 == 0) out.add("Note_on_c, 9, 39, 112")
    }
  }

  static heads_() {
    var out = []
    for (channel in [0, 1, 2, 3, 4, 5, 6, 10]) out.add("Control_c, %(channel), 123, 0")
    for (voice in voices_) {
      var channel = voice[0]
      out.add("Program_c, %(channel), %(voice[1])\nControl_c, %(channel), 10, %(voice[3])")
      out.add("Control_c, %(channel), 91, %(voice[4])\nControl_c, %(channel), 93, %(voice[5])")
    }
    out.add("Program_c, 10, 62\nControl_c, 10, 10, 46\nControl_c, 10, 91, 100")
    out.add("Program_c, 15, 118\nControl_c, 15, 7, 127\nControl_c, 15, 91, 90")
    var loud = __ring > 0 || (__fill != null && __fill != "down")
    var kit = __style == "menu" ? [100, 105] : (__style == "normal" ? [92, 120] : [96, 100])
    out.add("Control_c, 9, 7, %(loud ? 127 : kit[0])\nControl_c, 9, 91, %(kit[1])")
    return out.join("\n")
  }

  static library_() {
    __scale = [60, 62, 64, 65, 67, 69, 71, 72, 74, 76, 77, 79, 81, 83, 84, 86, 88]
    __harmony = {
      "menu": [[33, [52, 55, 59, 60]], [29, [52, 55, 57, 60]], [36, [52, 55, 59, 62]], [31, [50, 55, 57, 59]]],
      "normal": [[33, [57, 60, 64, 71]], [29, [57, 60, 64, 67]], [38, [57, 60, 62, 65]], [28, [55, 59, 62, 64]]],
      "error": [[38, [53, 57, 62, 64]], [38, [53, 57, 62, 64]], [34, [53, 57, 58, 62]], [36, [52, 55, 60, 62]]]
    }
    __riffs = {
      "menu": [[[0, 76, 6], [6, 71, 2], [8, 72, 4], [12, 71, 4]], [[0, 69, 12], [12, 72, 4]], [[0, 79, 6], [6, 76, 2], [8, 74, 8]], [[0, 71, 4], [4, 74, 4], [8, 76, 8]]],
      "normal": [[[0, 76, 12]], [[8, 72, 8]], [[0, 74, 10], [12, 72, 4]], [[0, 71, 16]]],
      "error": [[[0, 69, 16]], [[0, 74, 6], [6, 76, 10]], [[0, 77, 12], [12, 74, 4]], [[0, 76, 8], [8, 72, 8]]]
    }
    __tails = [[8], [8, 12], [8, 10, 12], [12, 14], [8, 11, 14]]
    __shapes = {
      "menu": [0, 1, 2, 3, 0, 1, 2, 3, 3, 2, 1, 0, 2, 3, 1, 2],
      "normal": [0, 1, 2, 3, 2, 1, 0, 1, 0, 1, 2, 3, 2, 1, 3, 2],
      "error": [0, 2, 1, 3, 0, 2, 1, 3, 0, 2, 1, 3, 2, 3, 1, 2]
    }
  }

  static section_() {
    var section = (__count / 8).floor
    __variation = section % 2 == 0 ? 0 : 1 + rand_(4)
  }

  static snap_(index, chord) {
    for (offset in [0, 1, -1, 2, -2]) {
      var at = (index + offset).clamp(0, __scale.count - 1)
      var color = __scale[at] % 12
      if (chord.any {|pitch| pitch % 12 == color }) return at
    }
    return index
  }

  static riff_(bar, chord) {
    var base = __riffs[__style][bar]
    if (__style != "normal" || __variation == 0) return base
    var answer = bar % 2 == 1
    if (__variation == 1 && answer && base[0][0] < 8) {
      var out = base.where {|note| note[0] < 8 }.toList
      var last = out[-1]
      out[-1] = [last[0], last[1], last[2].min(8 - last[0])]
      var index = 0
      while (__scale[index] < last[1]) index = index + 1
      var tail = __tails[rand_(__tails.count)]
      for (i in 0...tail.count) {
        index = (index + [-1, 1, 1, 2, -2][rand_(5)]).clamp(5, 13)
        var closing = i == tail.count - 1
        if (closing) index = snap_(index, chord)
        out.add([tail[i], __scale[index], (closing ? 16 : tail[i + 1]) - tail[i]])
      }
      return out
    }
    if (__variation == 2 && answer) {
      var out = []
      for (note in base) {
        if (note[2] < 8) {
          out.add(note)
          continue
        }
        for (i in 0...(note[2] / 2).floor) {
          if (i % 4 != 2) out.add([note[0] + i * 2, note[1], 2])
        }
      }
      return out
    }
    if (__variation == 3 && bar == 2) return base.map {|note| [note[0], note[1] + 12, note[2]] }.toList
    if (__variation == 4 && bar == 3) return [[0, 71, 8], [8, 76, 4], [12, 74, 4]]
    return base
  }

  static put_(lane, at, message) {
    if (at >= 32) return
    var line = __cells[lane][at]
    __cells[lane][at] = line == null ? message : message + "\n" + line
  }

  static append_(lane, at, message) {
    if (at >= 32) return
    var line = __cells[lane][at]
    __cells[lane][at] = line == null ? message : line + "\n" + message
  }

  static note_(at, lag, channel, pitch, velocity, length) {
    append_(lag, at, "Note_on_c, %(channel), %(pitch), %(velocity.round.min(127))")
    put_(0, at + length, "Note_off_c, %(channel), %(pitch), 0")
  }

  static drum_(at, lag, key, velocity) { append_(3 + lag, at, "Note_on_c, 9, %(key), %(velocity.round.min(127))") }

  static echo_(at, channel, pitch, velocity, length) {
    note_(at + 3, 1, channel, pitch, velocity * 0.5, length.min(2))
    note_(at + 6, 1, channel, pitch, velocity * 0.28, length.min(2))
  }

  static lead_(bar, chord, velocity) {
    for (note in riff_(bar, chord)) {
      note_(note[0], 1, 4, note[1], velocity, note[2])
      note_(note[0], 1, 8, note[1], velocity * 0.8, note[2])
      echo_(note[0], 5, note[1], velocity, note[2])
    }
  }

  static bar_() {
    for (lane in __cells) {
      for (i in 0...16) {
        lane[i] = lane[i + 16]
        lane[i + 16] = null
      }
    }
    if (__style == "normal" && __count % 8 == 0) section_()
    if (__ring > 0) __ring = __ring - 1
    var bar = __count % 4
    var root = __harmony[__style][bar][0]
    var chord = __harmony[__style][bar][1]
    var shape = __shapes[__style]
    if (__style == "menu") {
      for (pitch in chord) {
        note_(0, 0, 1, pitch + 12, 62, 16)
        note_(0, 0, 2, pitch + 12, 62, 16)
      }
      for (i in 0...16) note_(i, 0, 3, chord[shape[i]] + (i % 8 >= 4 ? 24 : 12), i % 3 == 0 ? 78 : 50, 1)
      if (__count < 2) {
        note_(0, 0, 0, root, 90, 15)
        return
      }
      for (i in 0...8) note_(i * 2, 0, 0, root + (i % 2 == 1 ? 12 : 0), i % 2 == 0 ? 112 : 92, 2)
      lead_(bar, chord, 104)
    } else if (__style == "normal") {
      for (pitch in chord) {
        note_(0, 0, 1, pitch, 70, 16)
        note_(0, 0, 2, pitch, 62, 16)
      }
      for (i in 0...16) note_(i, 0, 3, chord[shape[i]], i % 4 == 0 ? 58 : 40, 1)
      for (i in 0...8) note_(i * 2, 0, 0, root + (i == 7 ? 24 : 12), i % 4 == 0 ? 116 : 94, 1)
      if (__boost > 0 || __heat >= 60) {
        for (i in 0...8) note_(i * 2 + 1, 0, 0, root + 12, __boost > 0 ? 80 : 56, 1)
      }
      for (at in [0, 3, 6, 11]) {
        for (i in 0...3) note_(at, 0, 10, chord[i], at == 0 ? 104 : 88, 2)
      }
      lead_(bar, chord, 92)
      for (hit in [[0, 3], [3, 3], [6, 2], [8, 2], [10, 2], [12, 4]]) {
        note_(hit[0], 0, 6, root + 24, 100, hit[1])
        note_(hit[0], 0, 6, root + 31, 90, hit[1])
      }
    } else {
      for (pitch in chord) {
        note_(0, 0, 1, pitch + 12, 62, 16)
        note_(0, 0, 2, pitch + 12, 58, 16)
      }
      for (i in 0...16) {
        note_(i, 0, 3, chord[shape[i]] + 12, i % 3 == 0 ? 72 : 46, 1)
        note_(i, 0, 0, root, [118, 78, 92, 78][i % 4], 1)
        if (i % 4 == 2) note_(i, 0, 6, root + 12, 96, 1)
      }
      lead_(bar, chord, 84)
    }
    drums_()
  }

  static drums_() {
    var last = __count % 4 == 3
    if (__sad == 2) {
      drum_(0, 0, 36, 104)
      drum_(8, 0, 36, 92)
      for (i in 0...8) drum_(i * 2, 0, 42, i % 2 == 0 ? 56 : 36)
      if (last) drum_(14, 0, 41, 100)
      return
    }
    var combo = __sad == 0 && __combo > 1
    if (__style == "error") {
      for (at in [0, 4, 8, 12]) drum_(at, 0, 36, 114)
      for (at in [4, 12]) {
        drum_(at, 1, 38, 104)
        drum_(at, 1, 40, 84)
      }
      for (i in 0...16) drum_(i, 0, 42, [64, 34, 82, 34][i % 4])
      if (last) {
        for (tom in [[12, 47, 90], [13, 45, 98], [14, 43, 106], [15, 41, 116]]) drum_(tom[0], 0, tom[1], tom[2])
      }
    } else if (__style == "normal") {
      var drive = __sad == 0 && __boost > 0
      for (at in drive ? [0, 4, 8, 12] : [0, 8]) drum_(at, 0, 36, 116)
      if (!drive) drum_(10, 0, 36, 88)
      if (drive && __boost > 1) {
        drum_(4, 1, 39, 100)
        drum_(12, 1, 39, 100)
      }
      for (at in [4, 12]) {
        drum_(at, 1, 38, 106)
        drum_(at, 1, 40, at == 12 || __heat >= 60 ? 82 : 60)
      }
      for (i in 0...8) {
        var open = i % 2 == 1 && (combo || __ring > 0 || (drive && __boost > 1))
        drum_(i * 2, 0, open ? 46 : 42, i % 2 == 0 ? 72 : 46)
      }
      if (__heat >= 60 || drive) {
        for (i in 0...8) drum_(i * 2 + 1, 0, 42, drive ? 52 : 30)
      }
      if (last) {
        for (tom in [[13, 45, 86], [14, 43, 94], [15, 41, 104]]) drum_(tom[0], 0, tom[1], tom[2])
      }
    } else {
      for (at in [0, 8, 10]) drum_(at, 0, 36, 110)
      for (at in [4, 12]) {
        drum_(at, 1, 38, 118)
        drum_(at, 1, 40, 100)
        drum_(at, 1, 39, 76)
      }
      for (i in 0...8) drum_(i * 2, 0, 42, [108, 76, 96, 76][i % 4])
      if (last) {
        for (tom in [[10, 50, 104], [11, 50, 96], [12, 48, 108], [13, 47, 112], [14, 45, 116], [15, 43, 124]]) drum_(tom[0], 0, tom[1], tom[2])
      }
    }
    if (__ring > 0 && __sad == 0) {
      drum_(4, 2, 39, 112)
      drum_(12, 2, 39, 112)
    }
  }

  static table_(hits, kicks, metal) {
    var steps = []
    for (i in 0...16) steps.add([])
    for (hit in hits) {
      for (key in hit[1]) {
        steps[hit[0]].add("Note_on_c, 9, %(key), %((hit[2] * 0.86).round)")
        var synth = {50: 57, 48: 53, 47: 50, 45: 48, 43: 45, 41: 41}[key]
        if (synth != null) steps[hit[0]].add("Note_on_c, 15, %(synth), %(hit[2])")
        if (key == 38) steps[hit[0]].add("Note_on_c, 9, 39, %((hit[2] * 0.86).round)")
        if (key == 38) steps[hit[0]].add("Note_on_c, 9, 40, %(((hit[2] - 20) * 0.86).round)")
      }
    }
    for (at in kicks) steps[at].add("Note_on_c, 9, 36, 96")
    for (hit in metal) {
      for (key in hit[1]) steps[hit[0]].add("Note_on_c, 9, %(key), %(hit[2])")
    }
    return steps.map {|step| step.count == 0 ? null : step.join("\n") }.toList
  }

  static fills_() {
    __fills["down"] = table_([[8, [48], 108], [10, [47], 100], [11, [47], 86], [12, [45], 96], [13, [43], 88], [14, [43], 80], [15, [41], 92]], [8, 12], [])
    __fills["spare"] = table_([[8, [38], 100], [10, [38], 105], [11, [38], 90], [12, [48], 112], [13, [48], 108], [14, [45], 115], [15, [43], 122]], [8, 12], [[12, [39], 112], [15, [39], 118]])
    __fills["strike"] = table_([[8, [50], 96], [9, [50], 100], [10, [48], 104], [11, [48], 108], [12, [47], 112], [13, [45], 115], [14, [43, 38], 120], [15, [41, 38], 127]], [8, 10, 12, 14], [[8, [39], 116], [12, [39], 120], [14, [39], 124], [15, [39], 127]])
    __fills["combo2"] = table_([[0, [38], 90], [3, [38], 95], [6, [38], 100], [8, [50], 105], [9, [48], 100], [10, [38], 108], [11, [47], 112], [12, [38], 115], [13, [45], 115], [14, [38, 43], 122], [15, [38, 41], 127]], [0, 4, 8, 10, 12, 14], [[4, [39], 104], [8, [39], 115], [12, [39], 122], [15, [39], 127]])
    var roll = []
    for (i in 0...8) roll.add([i, [38], 64 + i * 8])
    roll.addAll([[8, [50], 112], [9, [50], 115], [10, [38], 115], [11, [48], 118], [12, [48], 120], [13, [47], 122], [14, [45, 38], 125], [15, [41, 38], 127]])
    __fills["combo3"] = table_(roll, [0, 4, 8, 10, 12, 13, 14, 15], [[4, [39], 104], [8, [39], 115], [12, [39], 122], [14, [39], 127]])
  }
}
