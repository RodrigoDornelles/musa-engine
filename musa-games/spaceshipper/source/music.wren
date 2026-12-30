class Music {
  static riffA_ { [[0, true], [8, false], [3, false], [10, false]] }
  static riffB_ { [[0, true], [10, false], [8, false], [7, false]] }
  static riffC_ { [[0, true], [3, false], [10, false], [5, false]] }
  static scale_ { [0, 2, 3, 5, 7, 8, 10] }
  static tempo_ { {"menu": 76, "play": 140, "over": 50} }

  static setup_() {
    for (mix in [[0, 100], [1, 75], [2, 95], [9, 100]]) Audio.setChannel(mix[0], "volume", mix[1])
    __held = {}
    __pick = Math.random({"seed": 140})
  }

  static note_(channel, note, velocity) {
    Audio.midi("Note_on_c, %(channel), %(note), %(velocity)")
    if (__held[channel] == null) __held[channel] = []
    __held[channel].add(note)
  }

  static release_(channel) {
    if (__held[channel] == null) return
    for (note in __held[channel]) Audio.midi("Note_off_c, %(channel), %(note), 0")
    __held[channel] = null
  }

  static silence() {
    if (__held == null) return
    for (channel in [0, 1, 2, 9]) release_(channel)
  }

  static start_(track) {
    if (__held == null) setup_()
    silence()
    __track = track
    __time = 0
    __step = 0
    __section = 0
    __riff = riffA_
    Audio.midi("Program_c, 0, 38\nProgram_c, 1, 81\nProgram_c, 2, %(track == "over" ? 95 : 89)")
  }

  static tick(track, dt) {
    if (__track != track) start_(track)
    __time = __time - dt
    if (__time > 0) return
    __time = __time + 30 / tempo_[track]
    step_()
    __step = __step + 1
    if (__step < 32) return
    __step = 0
    if (__track != "play") return
    __section = __section == 3 ? 1 : __section + 1
    __riff = __section == 2 ? (__pick.toNum < 0.5 ? riffB_ : riffC_) : riffA_
  }

  static key_(offset, octave) { 40 + offset + octave * 12 - (__track == "over" ? 2 : 0) }

  static step_() {
    var chord = __riff[(__step / 8).floor]
    var third = chord[1] ? 3 : 4
    var intro = __track != "play" || __section == 0
    if (__step % 8 == 0) {
      release_(2)
      for (interval in [0, third, 7]) note_(2, key_(chord[0] + interval, 2), 70)
      if (!intro) {
        release_(0)
        note_(0, key_(chord[0], 0), 100)
      }
    }
    if (intro) return
    release_(9)
    note_(9, 42, 55)
    var beat = __step % 2 == 0
    if (beat) note_(9, 36, 110)
    if (beat && (__step / 2).floor % 2 == 1) note_(9, 38, 95)
    var solo = __section == 3
    if (!solo && !beat) return
    release_(1)
    var offset = solo ? scale_[__step % 7] : chord[0] + [0, third, 7][__step % 3]
    note_(1, key_(offset, 1), 80)
  }
}
