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
    } else if (source is Map || source is List) {
      if (channel == "music") Audio.warn_("synthesized sounds are not supported on the music channel, using sfx")
      _channel = channel != null && channel != "music" ? channel : "sfx"
      var parts = source is Map ? [source] : source
      _id = Audio.synth_(parts.map {|part| Audio.part_(part) }.toList)
      if (source is Map && source["loop"] != null) this.loop = source["loop"]
      if (source is List && parts.any {|part| part["loop"] != null }) Audio.warn_("loop is not supported in a step, set it on the sound")
    } else {
      Fiber.abort("Audio.new expects a file path, a Map of synth settings or a List of them")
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
  adjust(volume) { adjust(volume, 0, 1) }
  adjust(volume, pan) { adjust(volume, pan, 1) }
  adjust(volume, pan, pitch) {
    if (_channel == "music") return Audio.warn_("adjust is not supported on the music channel")
    Audio.adjust_(_id, Audio.value_(volume), Audio.value_(pan), Audio.value_(pitch))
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
  static part_(part) {
    if (!(part is Map)) Fiber.abort("every step of a chained sound must be a Map")
    if (part.containsKey("modes")) return modal_(part)
    var from = value_(part["from"] || 440)
    var low = value_(part["lowpass"] || 0)
    var high = value_(part["highpass"] || 0)
    return [part["wave"] || "square", from, value_(part["to"] || from), part["attack"] || 0.005, part["hold"] || 0.1, part["release"] || 0.1, part["volume"] || 50, part["duty"] || 0.5,
      low, value_(part["lowpassTo"] || low), high, value_(part["highpassTo"] || high)]
  }
  static modal_(part) {
    for (key in part.keys) {
      if (!["modes", "strike", "hardness", "volume", "loop"].contains(key)) Fiber.abort("a modal sound does not take %(key)")
    }
    var modes = part["modes"]
    if (!(modes is List)) Fiber.abort("modes must be a List of [hz, decay, volume]")
    var out = ["modal", part.containsKey("strike") ? value_(part["strike"]) : 0.0022, part.containsKey("hardness") ? value_(part["hardness"]) : 0,
      part.containsKey("volume") ? value_(part["volume"]) : 100]
    for (mode in modes) {
      if (!(mode is List) || mode.count != 3) Fiber.abort("every mode is [hz, decay, volume]")
      out.add(value_(mode[0]))
      out.add(value_(mode[1]))
      out.add(value_(mode[2]))
    }
    return out
  }
  static value_(value) { value is Rng ? value.toNum : value }
  static warn_(message) { Engine.log("warning: " + message) }
  static midiFile_(path) {
    var extension = path.split(".")[-1]
    return ["mid", "midi", "xmf", "rmi"].contains(extension)
  }

  foreign static midi(csv)
  foreign static midi(type, channel, value)
  foreign static midi(type, channel, first, second)
  foreign static load_(path, stream)
  foreign static synth_(parts)
  foreign static play_(id, group, volume, pan, pitch, loop, limit)
  foreign static adjust_(id, volume, pan, pitch)
  foreign static music_(id, volume, loop)
  foreign static stop_(id)
  foreign static pause_(id, paused)
  foreign static loop_(id, loop)
  foreign static volume_(group, volume)
}

Audio.init_()
