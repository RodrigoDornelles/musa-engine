import "models/shape" for Shape

class Neon {
  static begin(high) {
    __solid = Shape.new()
    __spill = high ? Shape.new() : null
  }

  static solid { __solid }
  static spill { __spill }

  static models() { [__solid.model(), __spill == null ? null : __spill.model()] }
}
