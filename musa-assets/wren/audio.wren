class Audio {
  construct new(source) { init_(source, null) }
  construct new(source, channel) { init_(source, channel) }
  init_(source, channel) {
    _paused = false
    if (source is String) {
      var midi = Audio.midiFile_(source)
      if (midi && channel != null && channel != "music") Audio.warn_("a MIDI file only plays on the music channel")
      _channel = midi ? "music" : (channel != null ? channel : "sfx")
      _id = Audio.load_(source, _channel == "music")
    } else if (source is Map) {
      if (channel == "music") Audio.warn_("synthesized sounds are not supported on the music channel, using sfx")
      _channel = channel != null && channel != "music" ? channel : "sfx"
      var from = Audio.value_(source["from"] || 440)
      var to = Audio.value_(source["to"] || from)
      _id = Audio.synth_(source["wave"] || "square", from, to, source["attack"] || 0.005, source["hold"] || 0.1, source["release"] || 0.1, source["volume"] || 50, source["duty"] || 0.5)
    } else {
      Fiber.abort("Audio.new expects a file path or a Map of synth settings")
    }
  }
  channel { _channel }
  loop { _loop != null ? _loop : Audio.getChannel(_channel, "loop") }
  loop=(value) {
    _loop = value
    Audio.loop_(_id, value)
  }

  play() { play(100, 0, 1) }
  play(volume) { play(volume, 0, 1) }
  play(volume, pan) { play(volume, pan, 1) }
  play(volume, pan, pitch) {
    volume = Audio.value_(volume)
    pan = Audio.value_(pan)
    pitch = Audio.value_(pitch)
    if (_paused) resume()
    if (_channel == "music") {
      if (pan != 0 || pitch != 1) Audio.warn_("pan and pitch are not supported on the music channel")
      Audio.music_(_id, volume, loop)
    } else {
      Audio.play_(_id, _channel, volume, pan, pitch, loop, Audio.getChannel(_channel, "limit"))
    }
  }
  stop() {
    _paused = false
    Audio.stop_(_id)
  }
  pause() {
    _paused = true
    Audio.pause_(_id, true)
  }
  resume() {
    _paused = false
    Audio.pause_(_id, false)
  }

  static getChannel(channel, property) {
    var value = __channels[channel] == null ? null : __channels[channel][property]
    if (value != null) return value
    if (property == "volume") return 100
    if (property == "limit") return 16
    return channel == "music"
  }
  static setChannel(channel, property, value) {
    if (property != "volume" && property != "loop" && property != "limit") return warn_("channel property %(property) is not supported")
    if (channel is Num && property != "volume") return warn_("MIDI channels only support volume")
    if (__channels[channel] == null) __channels[channel] = {}
    __channels[channel][property] = value
    if (property != "volume") return
    if (channel is Num) {
      midi("Control_c, %(channel), 7, %((value.clamp(0, 100) * 1.27).round)")
    } else {
      volume_(channel, value)
    }
  }

  static init_() {
    __channels = {}
  }
  static value_(value) { value is Rng ? value.toNum : value }
  static warn_(message) { Engine.log("warning: " + message) }
  static midiFile_(path) {
    var extension = path.split(".")[-1]
    return ["mid", "midi", "xmf", "rmi"].contains(extension)
  }

  foreign static midi(csv)
  foreign static load_(path, stream)
  foreign static synth_(wave, from, to, attack, hold, release, volume, duty)
  foreign static play_(id, group, volume, pan, pitch, loop, limit)
  foreign static music_(id, volume, loop)
  foreign static stop_(id)
  foreign static pause_(id, paused)
  foreign static loop_(id, loop)
  foreign static volume_(group, volume)
}

Audio.init_()
