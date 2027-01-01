import "models/shape" for Shape

class Neon {
  static begin(high) {
    __solid = Shape.new()
    __trim = Shape.new()
    __spill = high ? Shape.new() : null
  }

  static solid { __solid }
  static trim { __trim }
  static spill { __spill }

  static models() { [__solid.model(), __spill == null ? null : __spill.model(), __trim.model()] }
}
