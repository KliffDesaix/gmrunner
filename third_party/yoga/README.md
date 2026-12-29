Yoga 3.2.1 (https://github.com/facebook/yoga, LICENSE), the layout engine GameMaker's flex panels use
too: only its `yoga` folder.

Changed for gmRunner:

- it compiles as C++17 rather than C++20 (concepts, designated initialisers, `std::bit_width`,
  defaulted comparisons, default values of bit fields)
- its namespace is `gmr::yoga` instead of `facebook::yoga`, and its functions have C++ names
  (`YGMacros.h`): the Switch's game list has another version of Yoga in the same program (Borealis's)
