LiquidFun 1.1.0 (Box2D 2.3 with particles, https://github.com/google/liquidfun, License.txt) without
its documentation, tests and the hand-written NEON code (`b2ParticleAssembly.neon.s`).

Changed for gmRunner, to do as GameMaker does: a fixture's category and mask have 32 bits instead of
16 (`b2Filter` in `Box2D/Dynamics/b2Fixture.h`), and damping is applied as in Box2D before 2.3
(`b2Island::Solve` in `Box2D/Dynamics/b2Island.cpp`).
