
class Physics {
  static new(options) { PhysicsWorld.new_(options) }
  static new() { PhysicsWorld.new_({}) }
  static check_(options, known, what) {
    if (!(options is Map)) Fiber.abort("%(what) options must be a Map")
    for (key in options.keys) {
      if (!known.contains(key)) Fiber.abort("%(what): unknown option %(key)")
    }
  }
  static get_(options, key, fallback) { options.containsKey(key) ? options[key] : fallback }
  static vec_(value, fill) {
    if (value == null) return [fill, fill, fill]
    if (value is Vec3) return [value.x, value.y, value.z]
    if (value is Vec2) return [value.x, value.y, fill]
    if (value is List && value.count == 3) return [value[0], value[1], value[2]]
    if (value is List && value.count == 2) return [value[0], value[1], fill]
    Fiber.abort("expected a Vec2, Vec3 or a list of numbers, got %(value)")
  }
  static index_(names, value, what) {
    for (i in 0...names.count) {
      if (names[i] == value) return i
    }
    Fiber.abort("unknown %(what) %(value), expected one of %(names)")
  }
}

class PhysicsWorld is World {
  foreign static create_(values)
  foreign static alive_(world)
  foreign static add_(world, values)
  foreign static has_(world, id)
  foreign static get_(world, id, what)
  foreign static set_(world, id, what, values)
  foreign static remove_(world, id)
  foreign static ids_(world)
  foreign static settled_(world)
  foreign static gravity_(world)
  foreign static setGravity_(world, values)
  foreign static step_(world, dt)
  foreign static update_(world, dt)
  foreign static joint_(world, type, a, b, values)
  foreign static limits_(world, joint, low, high)
  foreign static motor_(world, joint, velocity, force)
  foreign static jointValue_(world, joint)
  foreign static removeJoint_(world, joint)
  foreign static destroy_(world)

  construct new_(options) {
    Physics.check_(options, ["dimension", "gravity", "fixedStep", "iterations", "autoSleep"], "Physics.new")
    var dimension = Physics.get_(options, "dimension", 3)
    var gravity = Physics.vec_(Physics.get_(options, "gravity", [0, -9.81, 0]), 0)
    var values = [dimension, gravity[0], gravity[1], gravity[2], Physics.get_(options, "fixedStep", 1 / 60),
      Physics.get_(options, "iterations", 20), Physics.get_(options, "autoSleep", true) ? 1 : 0]
    _id = PhysicsWorld.create_(values)
    _dimension = dimension
    _bodies = {}
    _handlers = {}
    _onCollision = null
    super.gravity = dimension == 2 ? Vec2.new(gravity[0], gravity[1]) : Vec3.new(gravity[0], gravity[1], gravity[2])
  }

  id_ { _id }
  dimension { _dimension }
  alive { PhysicsWorld.alive_(_id) }
  gravity { alive ? PhysicsWorld.gravity_(_id) : super.gravity }
  gravity=(value) {
    var g = Physics.vec_(value, 0)
    super.gravity = _dimension == 2 ? Vec2.new(g[0], g[1]) : Vec3.new(g[0], g[1], g[2])
    PhysicsWorld.setGravity_(_id, g)
  }

  body(options) {
    Physics.check_(options, ["type", "shape", "size", "radius", "height", "position", "rotation", "velocity", "mass",
      "friction", "restitution", "linearDamping", "angularDamping", "category", "mask"], "world.body")
    var type = Physics.index_(["static", "dynamic"], Physics.get_(options, "type", "dynamic"), "body type")
    var shape = Physics.index_(["box", "sphere", "cylinder", "capsule"], Physics.get_(options, "shape", "box"), "shape")
    var size = Physics.vec_(Physics.get_(options, "size", [1, 1, 1]), 1)
    var position = Physics.vec_(options["position"], 0)
    var rotation = options["rotation"]
    rotation = rotation is Num ? planar_(rotation) : Physics.vec_(rotation, 0)
    var velocity = Physics.vec_(options["velocity"], 0)
    var values = [type, shape, size[0], size[1], size[2], Physics.get_(options, "radius", 0.5),
      Physics.get_(options, "height", 1), Physics.get_(options, "mass", 1), Physics.get_(options, "friction", 0.5),
      Physics.get_(options, "restitution", 0), Physics.get_(options, "linearDamping", 0),
      Physics.get_(options, "angularDamping", 0), Physics.get_(options, "category", 1), Physics.get_(options, "mask", 0xffffff),
      position[0], position[1], position[2], rotation[0], rotation[1], rotation[2], velocity[0], velocity[1], velocity[2]]
    return register_(PhysicsWorld.add_(_id, values))
  }

  planar_(angle) {
    if (_dimension != 2) Fiber.abort("in 3D a rotation is a Vec3 of radians")
    return [0, 0, angle]
  }

  register_(id) {
    _bodies.remove(id)
    _handlers.remove(id)
    return wrap_(id)
  }
  wrap_(id) {
    if (!_bodies.containsKey(id)) _bodies[id] = Body.new_(this, id)
    return _bodies[id]
  }
  find(id) { PhysicsWorld.has_(_id, id) ? wrap_(id) : null }
  bodies { PhysicsWorld.ids_(_id).map {|id| wrap_(id) }.toList }
  settled { PhysicsWorld.settled_(_id) }

  joint(type, options) {
    Physics.check_(options, ["bodyA", "bodyB", "anchor", "axis", "axis2"], "world.joint")
    var index = Physics.index_(["ball", "hinge", "slider", "fixed", "universal", "hinge2"], type, "joint type")
    var a = options["bodyA"]
    var b = options["bodyB"]
    if (!(a is Body) || !(b is Body)) Fiber.abort("a joint needs bodyA and bodyB")
    var anchor = options.containsKey("anchor") ? Physics.vec_(options["anchor"], 0) : Physics.vec_(a.position, 0)
    var axis = Physics.vec_(Physics.get_(options, "axis", [0, 0, 1]), 0)
    var axis2 = Physics.vec_(Physics.get_(options, "axis2", [0, 1, 0]), 0)
    var values = [anchor[0], anchor[1], anchor[2], axis[0], axis[1], axis[2], axis2[0], axis2[1], axis2[2]]
    return Joint.new_(this, PhysicsWorld.joint_(_id, index, a.id, b.id, values))
  }

  on(event, fn) {
    if (event != "collision") Fiber.abort("unknown event %(event)")
    _onCollision = fn
  }
  listen_(id, fn) { _handlers[id] = fn }

  step(dt) { dispatch_(PhysicsWorld.step_(_id, dt)) }
  update(dt) { dispatch_(PhysicsWorld.update_(_id, dt)) }

  dispatch_(events) {
    if (events == null) return
    var i = 0
    while (i < events.count && alive) {
      var a = find(events[i])
      var b = find(events[i + 1])
      var point = vector_(events[i + 2], events[i + 3], events[i + 4])
      var normal = vector_(events[i + 5], events[i + 6], events[i + 7])
      var depth = events[i + 8]
      var speed = events[i + 9]
      i = i + 10
      if (a == null || b == null) continue
      if (_onCollision != null) _onCollision.call(a, b, Contact.new_(point, normal, depth, speed))
      if (_handlers.containsKey(a.id) && a.alive && b.alive) _handlers[a.id].call(b, Contact.new_(point, normal, depth, speed))
      if (_handlers.containsKey(b.id) && a.alive && b.alive) _handlers[b.id].call(a, Contact.new_(point, -normal, depth, speed))
    }
  }
  vector_(x, y, z) { _dimension == 2 ? Vec2.new(x, y) : Vec3.new(x, y, z) }

  destroy() { PhysicsWorld.destroy_(_id) }
}

class Contact {
  construct new_(position, normal, depth, speed) {
    _position = position
    _normal = normal
    _depth = depth
    _speed = speed
  }
  position { _position }
  normal { _normal }
  depth { _depth }
  speed { _speed }
}

class Body {
  construct new_(world, id) {
    _world = world
    _id = id
  }
  id { _id }
  world { _world }
  alive { _world.alive && PhysicsWorld.has_(_world.id_, _id) }
  get_(what) { PhysicsWorld.get_(_world.id_, _id, what) }
  set_(what, values) { PhysicsWorld.set_(_world.id_, _id, what, values) }

  position { get_(0) }
  rotation { get_(1) }
  velocity { get_(2) }
  angularVelocity { get_(3) }
  mass { get_(4) }
  up { get_(5) }
  sleeping { get_(6) }
  category { get_(7) }
  mask { get_(8) }
  type { get_(9) ? "dynamic" : "static" }

  setPosition(v) { set_(0, Physics.vec_(v, 0)) }
  setRotation(v) { set_(1, v is Num ? _world.planar_(v) : Physics.vec_(v, 0)) }
  setVelocity(v) { set_(2, Physics.vec_(v, 0)) }
  setAngularVelocity(v) { set_(3, v is Num ? _world.planar_(v) : Physics.vec_(v, 0)) }
  applyForce(force) { set_(4, Physics.vec_(force, 0)) }
  applyForce(force, point) { set_(4, Physics.vec_(force, 0) + Physics.vec_(point, 0)) }
  applyImpulse(impulse) { set_(5, Physics.vec_(impulse, 0)) }
  applyImpulse(impulse, point) { set_(5, Physics.vec_(impulse, 0) + Physics.vec_(point, 0)) }
  sleep() { set_(6, []) }
  wake() { set_(7, []) }
  category=(value) { set_(8, [value]) }
  mask=(value) { set_(9, [value]) }

  on(event, fn) {
    if (event != "collision") Fiber.abort("unknown event %(event)")
    _world.listen_(_id, fn)
  }
  destroy() { PhysicsWorld.remove_(_world.id_, _id) }
}

class Joint {
  construct new_(world, id) {
    _world = world
    _id = id
  }
  id { _id }
  setLimits(low, high) { PhysicsWorld.limits_(_world.id_, _id, low, high) }
  setMotor(velocity, force) { PhysicsWorld.motor_(_world.id_, _id, velocity, force) }
  angle { PhysicsWorld.jointValue_(_world.id_, _id) }
  destroy() { PhysicsWorld.removeJoint_(_world.id_, _id) }
}
