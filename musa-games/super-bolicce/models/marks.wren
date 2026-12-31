import "models/shape" for Shape

class Marks {
  static build() {
    var position = Shape.new()
    position.color = Vec4.new(0.87, 0.02, 1.0, 1)
    position.tri(Vec3.new(-0.08, 0, -0.22), Vec3.new(0, 0, 0), Vec3.new(0.08, 0, -0.22))
    var aim = Shape.new()
    aim.color = Vec4.new(0.8, 0.79, 0.83, 1)
    for (i in 1..5) {
      var z = i * 1.2
      aim.tri(Vec3.new(-0.045, 0, z - 0.3), Vec3.new(0, 0, z), Vec3.new(0.045, 0, z - 0.3))
    }
    var quad = Shape.new()
    quad.front(-0.5, 0.5, -0.5, 0.5, 0)
    return {"position": position.model(), "aim": aim.model(), "quad": quad.model()}
  }
}
