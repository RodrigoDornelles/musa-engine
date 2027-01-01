class Fonts {
  static get(size) {
    if (__cache == null) __cache = {}
    if (!__cache.containsKey(size)) __cache[size] = Font.load("fonts/noto-sans-latin1.ttf", size)
    return __cache[size]
  }
}
