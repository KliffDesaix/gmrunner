// The array functions: what they return, what they change, and their offset and length arguments.
function gmt_is_even(_v) { return _v mod 2 == 0; }

function gmt_arrays() {
    gmt_check("array.create", function() { return [array_create(3), array_create(2, "x"), array_create(0)]; });
    gmt_check("array.create_shares", function() { var _a = array_create(2, [0]); _a[0][0] = 5; return _a; });
    gmt_check("array.create_ext", function() { return array_create_ext(3, function(_i) { return _i * _i; }); });
    gmt_check("array.copy", function() { var _a = [1, 2, 3], _b = [7, 8, 9, 10]; array_copy(_b, 1, _a, 0, 2); return _b; });
    gmt_check("array.copy_grows", function() { var _b = [7]; array_copy(_b, 3, [1, 2], 0, 2); return _b; });
    gmt_check("array.copy_past_end", function() { var _b = [7, 7, 7]; array_copy(_b, 0, [1, 2], 1, 5); return _b; });
    gmt_check("array.copy_overlap", function() { var _a = [1, 2, 3, 4]; array_copy(_a, 1, _a, 0, 3); return _a; });
    gmt_check("array.copy_negative", function() { var _b = [0, 0, 0]; array_copy(_b, 0, [1, 2, 3], -2, 2); return _b; });
    gmt_check("array.copy_backwards", function() { var _b = [0, 0, 0]; array_copy(_b, 0, [1, 2, 3], 2, -3); return _b; });
    gmt_check("array.assign_is_reference", function() { var _a = [1], _b = _a; _b[0] = 2; return _a; });
    gmt_check("array.write_past_end", function() { var _a = [1]; _a[3] = "x"; return _a; });
    gmt_check("array.delete", function() { var _a = [1, 2, 3, 4]; array_delete(_a, 1, 2); return _a; });
    gmt_check("array.delete_past_end", function() { var _a = [1, 2, 3, 4]; array_delete(_a, 2, 99); return _a; });
    gmt_check("array.delete_negative_index", function() { var _a = [1, 2, 3, 4]; array_delete(_a, -1, 1); return _a; });
    gmt_check("array.delete_backwards", function() { var _a = [1, 2, 3, 4]; array_delete(_a, 3, -2); return _a; });
    gmt_check("array.insert", function() { var _a = [1, 2]; array_insert(_a, 1, "a", "b"); return _a; });
    gmt_check("array.insert_past_end", function() { var _a = [1]; array_insert(_a, 3, "x"); return _a; });
    gmt_check("array.insert_negative", function() { var _a = [1, 2, 3]; array_insert(_a, -1, "x"); return _a; });
    gmt_check("array.push_pop_shift", function() { var _a = [1, 2, 3]; array_push(_a, 4, 5); return [array_pop(_a), array_shift(_a), _a]; });
    gmt_check("array.pop_empty", function() { return array_pop([]); });
    gmt_check("array.shift_empty", function() { return array_shift([]); });
    gmt_check("array.first_last", function() { return [array_first([4, 5, 6]), array_last([4, 5, 6])]; });
    gmt_check("array.first_empty", function() { return [array_first([]), array_last([])]; });
    gmt_check("array.get_set", function() { var _a = [1, 2]; array_set(_a, 0, "x"); array_set(_a, 3, "y"); return [array_get(_a, 0), _a]; });
    gmt_check("array.get_outside", function() { return array_get([1], 3); });
    gmt_check("array.resize", function() { var _a = [1, 2, 3], _b = [1]; array_resize(_a, 2); array_resize(_b, 3); return [_a, _b]; });
    gmt_check("array.equals", function() { return [array_equals([1, 2], [1, 2]), array_equals([1], [1, 2]), array_equals([[1]], [[1]]), array_equals(["1"], [1]), array_equals([], [])]; });
    gmt_check("array.compare", function() { var _a = [1], _b = _a; return [_a == _b, [1] == [1]]; });
    gmt_check("array.contains", function() { return [array_contains([1, 2, 3], 2), array_contains([1, 2, 3], 9), array_contains([1, 2, 3], 1, 1), array_contains([1, 2, 3], 3, 0, 2), array_contains(["1"], 1), array_contains([1, 2, 3], 1, -1, -3)]; });
    gmt_check("array.contains_ext", function() { return [array_contains_ext([1, 2, 3], [3, 9]), array_contains_ext([1, 2, 3], [3, 9], true), array_contains_ext([1, 2, 3], [3, 1], true), array_contains_ext([1, 2, 3], [])]; });
    gmt_check("array.get_index", function() { return [array_get_index([5, 6, 5], 5), array_get_index([5, 6, 5], 5, 1), array_get_index([5, 6, 5], 7), array_get_index([5, 6, 5], 5, -1, -3), array_get_index([5, 6, 5], 6, 2)]; });
    gmt_check("array.find_index", function() { return [array_find_index([1, 3, 4, 6], gmt_is_even), array_find_index([1, 3], gmt_is_even), array_find_index([2, 3, 4], gmt_is_even, 1), array_find_index([2, 3, 4], gmt_is_even, -1, -3)]; });
    gmt_check("array.any_all", function() { return [array_any([1, 2], gmt_is_even), array_any([], gmt_is_even), array_all([2, 4], gmt_is_even), array_all([2, 3], gmt_is_even), array_all([], gmt_is_even), array_all([1, 2, 4], gmt_is_even, 1)]; });
    gmt_check("array.filter", function() { var _a = [1, 2, 3, 4]; return [array_filter(_a, gmt_is_even), _a, array_filter(_a, gmt_is_even, 2), array_filter(_a, gmt_is_even, -1, -4)]; });
    gmt_check("array.filter_ext", function() { var _a = [1, 2, 3, 4], _b = [1, 2, 3, 4]; return [array_filter_ext(_a, gmt_is_even), _a, array_filter_ext(_b, gmt_is_even, 0, 2), _b]; });
    gmt_check("array.map", function() { var _a = [1, 2, 3]; return [array_map(_a, function(_v, _i) { return _v * 10 + _i; }), _a, array_map(_a, function(_v) { return -_v; }, 1, 1), array_map(_a, function(_v) { return -_v; }, -1, -3)]; });
    gmt_check("array.map_ext", function() { var _a = [1, 2, 3], _b = [1, 2, 3]; return [array_map_ext(_a, function(_v) { return -_v; }), _a, array_map_ext(_b, function(_v) { return -_v; }, 1, 1), _b]; });
    gmt_check("array.foreach", function() {
        global.gmt_text = "";
        array_foreach(["a", "b", "c"], function(_v, _i) { global.gmt_text += _v + string(_i); });
        global.gmt_text += "|";
        array_foreach(["a", "b", "c"], function(_v, _i) { global.gmt_text += _v + string(_i); }, 1, 1);
        global.gmt_text += "|";
        array_foreach(["a", "b", "c"], function(_v, _i) { global.gmt_text += _v + string(_i); }, -1, -2);
        return global.gmt_text;
    });
    gmt_check("array.reduce", function() {
        var _join = function(_p, _v, _i) { return string(_p) + string(_v) + "@" + string(_i) + " "; };
        return [array_reduce([1, 2, 3], _join), array_reduce([1, 2, 3], _join, "s"), array_reduce([1, 2, 3], _join, "s", 1, 1), array_reduce([], _join, 7), array_reduce([5], _join)];
    });
    gmt_check("array.reduce_empty", function() { return array_reduce([], function(_p, _v) { return _p + _v; }); });
    gmt_check("array.concat", function() { return [array_concat([1], [2, 3], []), array_concat([1])]; });
    gmt_check("array.union", function() { return [array_union([1, 2], [2, 3], [1, 4]), array_union([3, 1, 1], [])]; });
    gmt_check("array.intersection", function() { return [array_intersection([1, 2, 3, 2], [2, 3], [3, 2]), array_intersection([1], [2])]; });
    gmt_check("array.unique", function() { var _a = [3, 1, 3, 2, 1, "1"]; return [array_unique(_a), _a, array_unique(_a, 2), array_unique(_a, -1, -6)]; });
    gmt_check("array.unique_ext", function() { var _a = [3, 1, 3, 2, 1]; return [array_unique_ext(_a), _a]; });
    gmt_check("array.reverse", function() { var _a = [1, 2, 3, 4]; return [array_reverse(_a), _a, array_reverse(_a, 1, 2), array_reverse(_a, -1, -2)]; });
    gmt_check("array.reverse_ext", function() { var _a = [1, 2, 3, 4], _b = [1, 2, 3, 4]; return [array_reverse_ext(_a), _a, array_reverse_ext(_b, 1, 2), _b]; });
    gmt_check("array.copy_while", function() { return [array_copy_while([2, 4, 5, 6], gmt_is_even), array_copy_while([1, 2], gmt_is_even), array_copy_while([1, 2, 4, 5], gmt_is_even, 1)]; });
    gmt_check("array.shuffle_keeps", function() { var _a = [3, 1, 2], _b = array_shuffle(_a), _c = [3, 1, 2]; array_shuffle_ext(_c); array_sort(_b, true); array_sort(_c, true); return [_a, _b, _c]; });
    gmt_check("array.sort_down", function() { var _a = [3, 10, 2]; array_sort(_a, false); return _a; });
    gmt_check("array.sort_strings", function() { var _a = ["b", "B", "a", "10", "9"]; array_sort(_a, true); return _a; });
    gmt_check("array.sort_mixed", function() { var _a = ["b", 3, "1", 1, "a"]; array_sort(_a, true); return _a; });
    gmt_check("array.sort_function", function() { var _a = [3, 10, 2]; array_sort(_a, function(_x, _y) { return _y - _x; }); return _a; });
    gmt_check("array.sort_fractions", function() { var _a = [0.3, 0.1, 0.2]; array_sort(_a, function(_x, _y) { return _x - _y; }); return _a; });
    gmt_check("array.legacy_lengths", function() { var _a = [[1, 2, 3], [4]]; return [array_length_1d([1, 2]), array_height_2d(_a), array_length_2d(_a, 0), array_length_2d(_a, 1)]; });
    gmt_check("array.length_not_array", function() { return array_length(5); });
}
