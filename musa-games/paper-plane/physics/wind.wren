import "config/tuning" for Tuning

class Weather {
  construct new() {
    _wind = Wind.new({
      "seed": 5, "x": 0.3, "z": 1, "speed": Tuning.windSpeed, "gust": Tuning.windGust,
      "vortexCell": 80, "vortexDensity": 0.6, "vortexStrength": Tuning.vortexStrength
    })
  }

  wind { _wind }
  at(position) { _wind.at(position, Game.time) }
}
