import "logic/match" for Turn
import "logic/teams" for Teams

class Music {
  static setup() {
    banks_()
    __cells = []
    for (lane in 0...6) __cells.add(List.filled(32, null))
    __matches = 0
    __count = 0
    __intro = 3
    __drop = false
    __degree = 0
    __style = "menu"
    __menuSong = menuSong_()
    __game = null
    __song = __menuSong
    __voices = voiceList_(__song)
    __scene = null
    __queued = null
    __ask = null
    __rise = null
    __off = []
    __boost = 0
    __muted = false
    __quiet = false
    __gains = targets_()
    __speed = 100
    __flow = true
    __tempo = 900 / __song["tempo"]
    __step = 0
    __wait = 0
    __rest = 0
    __late = []
    __time = 0
    __last = -1
    __cue = null
    __total = 0
    __guttered = false
    __volume = null
    __paused = false
    __out = []
  }

  static banks_() {
    __scales = [[0, 2, 3, 5, 7, 8, 10]]
    __progressions = [[[0, 5, 2, 6], [5, 6, 0, 0], [0, 3, 5, 6], [5, 2, 6, 0], [3, 5, 0, 6], [0, 0, 5, 6]]]
    __jumps = [3, 4, 5]
    __tempos = [86, 90, 96, 100]
    __rhythms = [
      [[0, 8], [8, 8]],
      [[0, 12], [12, 4]],
      [[0, 6], [6, 10]],
      [[0, 8], [8, 4], [12, 4]],
      [[4, 4], [8, 8]],
      [[0, 4], [4, 12]],
      [[0, 16]]
    ]
    __cadences = [[[0, 16]], [[0, 8], [8, 8]], [[0, 4], [4, 12]]]
    var four = [0, 4, 8, 12]
    var eighths = [0, 2, 4, 6, 8, 10, 12, 14]
    __drums = [
      [[36, [0, 4, 8, 12], 112], [38, [4, 12], 96], [39, [4, 12], 44], [42, [0, 2, 4, 6, 8, 10, 12, 14], 40], [54, [0, 4, 8, 12], 38]],
      [[36, [0, 10], 114], [38, [8], 112], [42, [0, 4, 8, 12], 48], [54, [0, 4, 8, 12], 34]],
      [[36, [0, 3, 6, 8, 11, 14], 112], [38, [4, 12], 92], [42, [0, 4, 8, 12], 46]],
      [[36, [0, 4, 8, 12], 110], [39, [4, 12], 70], [46, [0, 3, 6, 9, 12, 15], 46]],
      [[36, [0, 6, 12], 116], [38, [2, 8, 14], 78], [42, [0, 2, 4, 6, 8, 10, 12, 14], 34]],
      [[36, [0, 10], 114], [38, [8], 108], [42, [0, 4, 8, 12], 52], [42, [1, 5, 9, 13], 32, 1 / 3], [42, [2, 6, 10, 14], 32, 2 / 3]],
      [[36, [0, 4, 8, 12], 110], [38, [4, 12], 96], [42, [0, 4, 8, 12], 50], [42, [2, 6, 10, 14], 38, 2 / 3]],
      [[36, [0, 10], 114], [38, [4, 12], 104], [46, [2, 6, 10, 14], 46], [42, [0, 4, 8, 12], 26]],
      [[36, [0, 2, 10, 11], 110], [38, [4, 12], 104], [38, [7, 9, 15], 40], [42, [0, 2, 4, 6, 8, 10, 12, 14], 40]],
      [[36, [0, 2, 3, 4, 6, 7, 8, 10, 11, 12, 14, 15], 98], [38, [4, 12], 104], [42, [0, 4, 8, 12], 44]],
      [[36, [0, 3, 9, 11, 14], 114], [38, [4, 12], 100], [42, [2, 6, 10, 14], 48], [42, [0, 4, 8, 12], 26]],
      [[36, [0, 8, 10], 112], [38, [5, 13], 110], [42, [0, 4, 8, 12], 48]],
      [[36, [0, 4, 8, 12], 110], [38, [4, 12], 96], [42, [0, 1, 2, 3, 8, 9, 10], 40], [46, [14], 48]]
    ]
    __basses = [
      [[0, 2, 0], [2, 2, 0], [4, 2, 0], [6, 2, 0], [8, 2, 0], [10, 2, 0], [12, 2, 0], [14, 2, 0]],
      [[0, 2, 0], [2, 2, 0], [4, 2, 0], [6, 2, 0], [8, 2, 0], [10, 2, 0], [12, 2, 0], [14, 2, 4]],
      [[0, 4, 0], [4, 4, 0], [8, 4, 0], [12, 4, 0]],
      [[0, 2, 0], [2, 1, 0], [3, 2, 0], [6, 2, 0], [8, 2, 0], [10, 1, 0], [11, 2, 0], [14, 2, 0]]
    ]
    __lift = [[0, 2, 0], [2, 2, 7], [4, 2, 0], [6, 2, 7], [8, 2, 0], [10, 2, 7], [12, 2, 0], [14, 2, 7]]
    __arps = [[0, 1, 2, 3], [0, 2, 1, 3], [0, 1, 2, 1], [3, 2, 1, 0]]
    __comps = [[0], [0, 8], [0, 6], [0, 10]]
    __arrangements = [
      [38, 89, 95, 81, 81, 89],
      [39, 89, 50, 81, 81, 81],
      [38, 90, 89, 4, 81, 95],
      [39, 95, 50, 81, 81, 90],
      [38, 50, 89, 90, 81, 81]
    ]
  }

  static chord {
    var notes = [0, 2, 4].map {|step| pitch_(__song, __degree + step) }.toList
    var root = fold_(notes[0], 53)
    return notes.map {|note| root + (note - notes[0]) % 12 }.toList
  }

  static menu() {
    if (__scene == "menu") return
    __scene = "menu"
    cut_()
    __queued = __menuSong
    __paused = false
  }

  static start() {
    __scene = "game"
    __paused = false
    cut_()
    __matches = __matches + 1
    __seed = (__time * 7 + __matches * 131 + Math.random(0, 65536)) % 65537
    __game = song_(__game == null ? __menuSong : __game)
    __queued = __game
  }

  static seed(value) { __seed = value % 65537 }

  static rand_(n) {
    __seed = (__seed * 75 + 74) % 65537
    return ((__seed * n) / 65537).floor
  }

  static pick_(list) { list[rand_(list.count)] }

  static cut_() {
    var out = []
    if (__rise != null) {
      __rise = null
      __step = 0
      silence_(out, [0, 1, 2, 3, 4, 5, 6, 8, 10])
    }
    __ask = null
    __off.clear()
    __boost = 0
    __muted = false
    __quiet = false
    __cue = null
    __total = 0
    __guttered = false
    __turn = 0
    __speed = 100
    __flow = true
    if (out.count > 0) Audio.midi(out.join("\n"))
  }

  static silence_(out, channels) {
    for (channel in channels) out.add("Control_c, %(channel), 123, 0")
  }

  static paused(value) { __paused = value }

  static follow_(match) {
    __turn = Teams.of(match.player, match.teams) % 6
    var total = 0
    for (rolls in match.allRolls) total = total + rolls.count
    if (total == 0 && __total > 0) {
      __cue = null
      __boost = 0
      __muted = false
      __speed = 100
      __flow = true
      __game = song_(__game)
      __queued = __game
    }
    __total = total
    if (match.state == Turn.rolling) {
      if (match.gutter != 0 && !__guttered) {
        __guttered = true
        __muted = true
        __thin = true
      }
    } else if (match.state == Turn.scoring) {
      if (__cue == total) return
      __cue = total
      var kind = match.result
      if (kind == "strike" || kind == "spare") {
        pace_(2)
        __flow = true
      } else {
        if (!match.fresh) pace_(-2)
        if (!match.fresh || __guttered || kind == "miss") __flow = false
      }
      if (kind == "strike") {
        __muted = false
        __ask = kind
      } else if (kind == "spare") {
        if (!__muted) __ask = kind
        __muted = false
      } else if (__guttered || kind == "miss") {
        if (!__muted) __thin = false
        if (__guttered) __thin = true
        __muted = true
      }
    } else if (match.state == Turn.over) {
      if (__cue == "over") return
      __cue = "over"
      __muted = false
      __ask = "spare"
    } else if (match.state == Turn.prepare || match.aiming) {
      __guttered = false
    }
  }

  static pace_(change) { __speed = (__speed + change).clamp(84, 110) }

  static goal_ { 900 / __song["tempo"] * (__style == "game" ? 100 / __speed : 1) }

  static lead_ {
    var own = __voice == null || __voice == 0 ? __voices[4][1] : [81, 62, 5, 27, 90, 18][__voice]
    return "Program_c, 4, %(__quiet && __lean == true ? 7 : own)\nProgram_c, 5, %(own)"
  }

  static targets_() {
    if (__queued != null && __queued != __song) return [1, 0.8, 0.8, 0.8, 0, 0, 0, 0]
    if (__quiet) return __lean == true ? [1, 0, 0, 0, 0.5, 0, 0, 0] : [1, 0.6, 0.6, 0, 1, 1, 0, 0]
    if (__boost > 0) return [1, 1, 1, 1, 1, 1, 0.7, 0.7]
    if (__style == "menu") return [1, 1, 1, 1, 1, 1, 0, 0]
    return [1, 1, 1, 0.9, 1, 1, 0, 0]
  }

  static tick() { tick(null) }
  static mark { __mark == null ? 0 : __mark }
  static pulses { __pulses == null ? 0 : __pulses }
  static strong { __strong == true }
  static pulse { __hit == null || __quiet ? 0 : (1 - (__time - __hit) / 18).max(0) }
  static swell { __soft == null || __quiet ? 0 : (1 - (__time - __soft) / 9).max(0) }
  static tick(match) {
    var now = (Game.time * 60).round
    if (now <= __last && __last - now < 120) return
    __last = now
    if (match != null) follow_(match)
    __time = __time + 1
    var out = __out
    out.clear()
    if (__time % 3 == 0) wow_()
    for (entry in __late) {
      entry[0] = entry[0] - 1
      if (entry[0] == 0) out.add(entry[1])
    }
    while (__late.count > 0 && __late[0][0] <= 0) __late.removeAt(0)
    if (__wait > 0) {
      __wait = __wait - 1
    } else {
      var at = __step
      step_(out)
      if (at == 0 && __step != 0) __hit = __time
      if (at % 4 == 0 && __step != at) {
        __soft = __time
        __pulses = (__pulses == null ? 0 : __pulses) + 1
      }
      if (__step != at) {
        if (at == 0) __bar = (__bar == null ? 0 : __bar) + 1
        if (__flow && !__quiet && __bar != null) {
          __mark = __bar * 16 + at
          __strong = at % 8 == 0
        }
      }
    }
    volume_()
    if (out.count > 0) Audio.midi(out.join("\n"))
  }

  static volume_() {
    var target = (__style == "menu" ? 64 : 56) * (__paused ? 0.5 : 1)
    var value = __volume == null ? target : __volume + (target - __volume).clamp(-4, 4)
    if (__volume == value) return
    __volume = value
    Audio.setChannel("midi", "volume", value)
  }

  static wow_() {
    var seconds = __time / 60
    var drift = 4 * (0.7 * (3.4558 * seconds).sin + 0.3 * (1.4451 * seconds + 1).sin)
    for (voice in __voices) {
      var bend = (8192 + (voice[6] + drift * voice[7]) * 40.96).round
      Audio.midi("Pitch_bend_c", voice[0], bend)
    }
  }

  static voiceList_(song) {
    var set = __arrangements[song["arrangement"]]
    return [
      [0, set[0], 100, 64, 20, 20, -4, 0.3], [1, set[1], 72, 24, 127, 127, -9, 0.6], [2, set[2], 68, 104, 127, 127, 7, 0.6], [3, set[3], 40, 94, 110, 110, -5, 0.4],
      [4, set[4], 56, 60, 100, 90, -5, 0.5], [5, set[4], 52, 108, 127, 90, 5, 0.5], [6, 81, 40, 40, 90, 50, 0, 0.3], [8, set[5], 26, 76, 110, 60, 5, 0.3]
    ]
  }

  static mix_(out, channel) {
    if (channel == 7) {
      out.add("Control_c, 10, 7, %((62 * __gains[7]).round)")
      return
    }
    out.add("Control_c, %(channel), 7, %((__voices[channel][2] * __gains[channel]).round)")
    if (channel == 4) out.add("Control_c, 8, 7, %((__voices[7][2] * (__quiet ? 0 : __gains[4])).round)")
  }

  static fade_(out) {
    var targets = targets_()
    for (channel in 0..7) {
      var from = __gains[channel]
      var to = targets[channel]
      if (from == to) continue
      __gains[channel] = to > from ? (from + 1 / 16).min(to) : (from - 1 / 12).max(to)
      mix_(out, channel)
    }
  }

  static step_(out) {
    for (message in __off) out.add(message)
    __off.clear()
    if (__step % 4 == 0 && __rise == null) {
      if (__ask == "strike" && (__step == 4 || __step == 8) || __ask == "spare" && __step == 12) {
        startRise_(out)
      } else if (__muted != __quiet || __quiet && __thin != __lean) {
        __quiet = __muted
        __lean = __thin
        __gains = targets_()
        if (__quiet) silence_(out, __lean == true ? [1, 2, 3, 5, 6, 8, 10] : [3, 6, 8, 10])
        out.add(lead_)
        for (channel in 0..7) mix_(out, channel)
      }
    }
    if (__rise != null) {
      rise_(out)
    } else {
      play_(out)
    }
    var goal = goal_
    __tempo = __tempo + (goal - __tempo).clamp(-0.12, 0.12)
    var length = __tempo + __rest
    __wait = length.floor - 1
    __rest = length - length.floor
  }

  static play_(out) {
    if (__step == 0) {
      var drop = __drop
      __drop = false
      if (__queued != null) {
        if (__queued != __song) {
          __song = __queued
          __voices = voiceList_(__song)
          __style = __song == __menuSong ? "menu" : "game"
          if (drop) {
            __tempo = goal_
          } else {
            __gains = [1, 0.6, 0.6, 0.6, 0, 0, 0, 0]
          }
        }
        __queued = null
      }
      if (drop) __gains = targets_()
      var voice = __style == "game" && __turn != null ? __turn : 0
      if (__voice != voice) {
        __voice = voice
        out.add(lead_)
      }
      bar_()
      out.add(heads_())
      out.add(lead_)
      for (channel in 0..7) mix_(out, channel)
      if (drop) out.add("Note_on_c, 9, 49, 68\nNote_on_c, 9, 36, 112")
    }
    fade_(out)
    for (lane in 0...3) emit_(out, __cells[lane][__step], lane)
    for (lane in 0...3) emit_(out, __cells[lane + 3][__step], lane)
    if (__swung != null) {
      for (late in __swung[__step]) emit_(out, late[1], (__tempo * late[0]).round)
    }
    __step = __step + 1
    if (__step == 16) {
      __step = 0
      __count = __count + 1
    }
  }

  static startRise_(out) {
    var kind = __ask
    __ask = null
    var degree = __song["progression"][__count % 4]
    var length = 16 - __step
    var steps = length == 4 ? [0, 1, 2, 3] : (length == 8 ? (0...8).toList : [0, 2, 4, 6, 8, 9, 10, 11])
    var scale = kind == "strike" ? [0, 2, 3, 4, 6, 7, 9, 11] : [0, 3, 4, 7]
    var base = __song["tonic"] > 55 ? -7 : 0
    var notes = {}
    for (j in 0...steps.count) notes[steps[j]] = pitch_(__song, base + scale[j])
    __rise = {"kind": kind, "at": 0, "length": length, "from": __step, "notes": notes, "root": bass_(__song, degree), "count": 0}
    __quiet = false
    out.add(lead_)
    for (lane in __cells) {
      for (i in 0...32) lane[i] = null
    }
    __late.clear()
    silence_(out, [0, 3, 4, 5, 6, 8, 10])
    __gains = [1, 1, 1, 1, 1, 1, 0, 0]
    for (channel in 0..7) mix_(out, channel)
  }

  static rise_(out) {
    var at = __rise["at"]
    var strike = __rise["kind"] == "strike"
    var beat = __rise["from"] + at
    var pitch = __rise["notes"][at]
    if (pitch != null) {
      var j = __rise["count"]
      __rise["count"] = j + 1
      var velocity = 58 + j * (strike ? 7 : 14)
      out.add("Note_on_c, 4, %(pitch), %(velocity)\nNote_on_c, 8, %(pitch), %(velocity - 20)")
    }
    if (beat % 2 == 0) {
      tone_(out, 0, __rise["root"], 104)
      out.add("Note_on_c, 9, 42, %(46 + at * 2)")
    }
    if (strike) {
      if (beat == 4 || beat == 8 || beat == 10 || beat >= 12) out.add("Note_on_c, 9, 38, %(62 + at * 4)")
    } else if (beat % 4 == 0) {
      out.add("Note_on_c, 9, 36, 112\nNote_on_c, 9, 38, 88")
    }
    __rise["at"] = at + 1
    __step = __step + 1
    if (__step < 16) return
    for (held in __rise["notes"].values) __off.add("Note_off_c, 4, %(held), 0\nNote_off_c, 8, %(held), 0")
    __step = 0
    __count = __count + 1
    if (strike && __scene == "game") {
      __game = song_(__song)
      __queued = __game
      __boost = 0
      __count = 0
    } else {
      __boost = 4
    }
    __rise = null
    __drop = true
  }

  static tone_(out, channel, pitch, velocity) {
    out.add("Note_on_c, %(channel), %(pitch), %(velocity)")
    __off.add("Note_off_c, %(channel), %(pitch), 0")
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

  static heads_() {
    var out = []
    silence_(out, [0, 1, 2, 3, 4, 5, 6, 8, 10])
    for (voice in __voices) {
      var channel = voice[0]
      out.add("Program_c, %(channel), %(voice[1])\nControl_c, %(channel), 10, %(voice[3])")
      out.add("Control_c, %(channel), 91, %(voice[4])\nControl_c, %(channel), 93, %(voice[5])")
    }
    out.add("Program_c, 10, 62\nControl_c, 10, 10, 46\nControl_c, 10, 91, 100")
    out.add("Control_c, 9, 7, %(__style == "menu" ? 100 : 92)\nControl_c, 9, 91, %(__style == "menu" ? 105 : 120)")
    return out.join("\n")
  }

  static pitch_(song, index) {
    var octave = (index / 7).floor
    return song["tonic"] + 12 * octave + __scales[song["mode"]][index - 7 * octave]
  }

  static bass_(song, index) {
    var pitch = pitch_(song, index) - 24
    return pitch < 28 ? pitch + 12 : pitch
  }

  static menuSong_() {
    __seed = 4099
    var song = {"tonic": 57, "mode": 0, "progression": [0, 5, 2, 6], "tempo": 90, "drums": 0, "bass": 0, "arp": 0, "comp": 0, "arrangement": 0}
    melody_(song)
    return song
  }

  static other_(list, previous) { (previous + 1 + rand_(list.count - 1)) % list.count }

  static song_(previous) {
    var interval = pick_(__jumps)
    var tonic = previous["tonic"] + interval
    if (tonic > 61) tonic = previous["tonic"] - interval
    var mode = 0
    var last = previous["tempo"]
    var down = rand_(24) < last * __speed / 100 - 82
    var tempos = __tempos.where {|tempo| down ? tempo < last : tempo > last }.toList
    if (tempos.isEmpty) tempos = __tempos.where {|tempo| tempo != last }.toList
    var song = {
      "tonic": tonic, "mode": mode, "progression": pick_(__progressions[mode]), "tempo": pick_(tempos),
      "drums": other_(__drums, previous["drums"]), "bass": other_(__basses, previous["bass"]),
      "arrangement": other_(__arrangements, previous["arrangement"]), "arp": rand_(__arps.count), "comp": rand_(__comps.count)
    }
    melody_(song)
    return song
  }

  static moves_() { (0...4).map {|i| [-1, -1, 1, 1, 0, -2][rand_(6)] }.toList }

  static melody_(song) {
    var base = -7
    while (pitch_(song, base) < 55) base = base + 1
    var main = pick_(__rhythms)
    var answer = pick_(__rhythms)
    var moves = moves_()
    var replies = moves_()
    var start = base + [2, 4][rand_(2)]
    var endings = [pick_(__cadences), pick_(__cadences)]
    var phrases = []
    for (take in 0...2) {
      var bars = []
      var at = start
      for (bar in 0...4) {
        var degree = song["progression"][bar]
        if (bar == 2) at = start
        var rhythm = bar == 3 ? endings[take] : (bar == 1 ? answer : main)
        var steps = bar % 2 == 0 ? moves : replies
        var notes = []
        for (i in 0...rhythm.count) {
          var move = steps[i % 4]
          var index = (at + move).clamp(base, base + 7)
          if (rhythm[i][0] % 4 == 0 || rhythm[i][1] >= 3) {
            index = chordal_(index, degree, move, base)
          } else if ([1, 5].contains((index + 14) % 7)) {
            index = index + (index > base ? -1 : 1)
          }
          if (bar == 3 && i == rhythm.count - 1) index = root_(index, degree, base)
          notes.add([rhythm[i][0], index, rhythm[i][1]])
          at = index
        }
        bars.add(notes)
      }
      phrases.add(bars)
    }
    song["melody"] = phrases
  }

  static root_(index, degree, base) {
    var best = null
    for (near in base..(base + 7)) {
      if ((near - degree + 28) % 7 == 0 && (best == null || (near - index).abs < (best - index).abs)) best = near
    }
    return best
  }

  static chordal_(index, degree, move, base) {
    var way = move < 0 ? -1 : 1
    for (offset in 0...7) {
      for (near in [index + offset * way, index - offset * way]) {
        if (near >= base && near <= base + 7 && [0, 2, 4].contains((near - degree + 28) % 7)) return near
      }
    }
    return index
  }

  static fold_(pitch, low) {
    while (pitch < low) pitch = pitch + 12
    while (pitch >= low + 12) pitch = pitch - 12
    return pitch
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
    append_(lag, at, "Note_on_c, %(channel), %(pitch), %(velocity)")
    put_(0, at + length, "Note_off_c, %(channel), %(pitch), 0")
  }

  static drum_(at, lag, key, velocity) { append_(3 + lag, at, "Note_on_c, 9, %(key), %(velocity)") }

  static bar_() {
    for (lane in __cells) {
      for (i in 0...16) {
        lane[i] = lane[i + 16]
        lane[i + 16] = null
      }
    }
    if (__intro > 0) __intro = __intro - 1
    var boost = __boost > 0
    if (__boost > 0) __boost = __boost - 1
    var song = __song
    var degree = song["progression"][__count % 4]
    __degree = degree
    var voiced = [0, 2, 4].map {|step| fold_(pitch_(song, degree + step), 50) }.toList
    var chord = [0, 2, 4].map {|step| fold_(pitch_(song, degree + step), 48) }.toList
    chord.add(chord[0] + 12)
    var low = [0, 4].map {|step| fold_(pitch_(song, degree + step), 43) }.toList
    for (i in 0...3) {
      note_(0, 0, 1, voiced[i], 66, 16)
      note_(0, 0, 2, voiced[i], 60, 16)
    }
    var arp = __arps[song["arp"]]
    var rate = boost ? 2 : 4
    for (i in 0...(16 / rate)) note_(i * rate, 0, 3, chord[arp[i % arp.count]], i % 2 == 0 ? 52 : 40, rate)
    if (__style == "menu" && __intro > 0) {
      note_(0, 0, 0, bass_(song, degree), 90, 15)
      return
    }
    for (hit in boost ? __lift : __basses[song["bass"]]) note_(hit[0], 0, 0, bass_(song, degree + hit[2]), hit[0] % 4 == 0 ? 112 : 94, hit[1])
    for (at in __comps[song["comp"]]) {
      for (i in 0...3) note_(at, 0, 10, voiced[i], 80, 4)
      note_(at, 0, 6, low[0], 80, 4)
      note_(at, 0, 6, low[1], 72, 4)
    }
    var phrase = song["melody"][(__count / 4).floor % 2]
    for (note in phrase[__count % 4]) {
      var pitch = pitch_(song, note[1])
      note_(note[0], 1, 4, pitch, 90, note[2])
      note_(note[0], 1, 8, pitch, 58, note[2])
    }
    drums_(boost)
  }

  static drums_(boost) {
    __swung = (0...16).map {|i| [] }.toList
    for (hit in __drums[__song["drums"]]) {
      var key = hit[0]
      for (at in hit[1]) {
        if (hit.count > 3) {
          __swung[at].add([hit[3], "Note_on_c, 9, %(key), %(hit[2])"])
        } else {
          drum_(at, key == 38 || key == 39 ? 1 : 0, key, hit[2])
        }
      }
    }
    if (!boost) return
    for (at in [4, 12]) drum_(at, 1, 40, 70)
    for (at in [2, 6, 10, 14]) drum_(at, 0, 46, 44)
    for (at in [1, 3, 5, 7, 9, 11, 13, 15]) drum_(at, 0, 42, 28)
  }
}
