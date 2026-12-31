// Buffers: every value type, the four kinds of buffer, seeking, hashing, copying and files.
function gmt_buffer_bytes(_b) {
    var _s = "";
    for (var _i = 0; _i < buffer_get_size(_b); _i++) _s += (_i > 0 ? " " : "") + string(buffer_peek(_b, _i, buffer_u8));
    return _s;
}

// _value written as _type and read back, with the position afterwards.
function gmt_buffer_round_trip(_type, _value) {
    var _b = buffer_create(16, buffer_fixed, 1);
    buffer_write(_b, _type, _value);
    var _at = buffer_tell(_b);
    buffer_seek(_b, buffer_seek_start, 0);
    var _r = [buffer_read(_b, _type), _at];
    buffer_delete(_b);
    return _r;
}

function gmt_buffer_of(_text) {
    var _b = buffer_create(string_byte_length(_text), buffer_fixed, 1);
    buffer_write(_b, buffer_text, _text);
    return _b;
}

function gmt_buffers() {
    gmt_check("buffer.u8", function() { return [gmt_buffer_round_trip(buffer_u8, 200), gmt_buffer_round_trip(buffer_u8, 300), gmt_buffer_round_trip(buffer_u8, -1), gmt_buffer_round_trip(buffer_u8, 1.9)]; });
    gmt_check("buffer.s8", function() { return [gmt_buffer_round_trip(buffer_s8, -5), gmt_buffer_round_trip(buffer_s8, 200)]; });
    gmt_check("buffer.u16", function() { return [gmt_buffer_round_trip(buffer_u16, 65535), gmt_buffer_round_trip(buffer_u16, 65537)]; });
    gmt_check("buffer.s16", function() { return [gmt_buffer_round_trip(buffer_s16, -300), gmt_buffer_round_trip(buffer_s16, 40000)]; });
    gmt_check("buffer.u32", function() { return [gmt_buffer_round_trip(buffer_u32, 4294967295), gmt_buffer_round_trip(buffer_u32, -1)]; });
    gmt_check("buffer.s32", function() { return [gmt_buffer_round_trip(buffer_s32, -70000), gmt_buffer_round_trip(buffer_s32, 3000000000)]; });
    gmt_check("buffer.u64", function() { return [gmt_buffer_round_trip(buffer_u64, 5000000000), gmt_buffer_round_trip(buffer_u64, int64(-1))]; });
    gmt_check("buffer.f16", function() { return [gmt_buffer_round_trip(buffer_f16, 1.5), gmt_buffer_round_trip(buffer_f16, -0.25), gmt_buffer_round_trip(buffer_f16, 65504)]; });
    gmt_check("buffer.f32", function() { return [array_get(gmt_buffer_round_trip(buffer_f32, 0.1), 0) == 0.1, gmt_buffer_round_trip(buffer_f32, 0.5)]; });
    gmt_check("buffer.f64", function() { return [array_get(gmt_buffer_round_trip(buffer_f64, 0.1), 0) == 0.1, array_get(gmt_buffer_round_trip(buffer_f64, power(10, 100)), 1)]; });
    gmt_check("buffer.bool", function() { return [gmt_buffer_round_trip(buffer_bool, true), gmt_buffer_round_trip(buffer_bool, 0), gmt_buffer_round_trip(buffer_bool, 5)]; });
    gmt_check("buffer.string", function() { return gmt_buffer_round_trip(buffer_string, "hé"); });
    gmt_check("buffer.text", function() { return gmt_buffer_round_trip(buffer_text, "hé"); });
    gmt_check("buffer.write_returns", function() { var _b = buffer_create(2, buffer_fixed, 1); return [buffer_write(_b, buffer_u8, 1), buffer_write(_b, buffer_u32, 1), buffer_tell(_b)]; });
    gmt_check("buffer.sizeof", function() { return [buffer_sizeof(buffer_u8), buffer_sizeof(buffer_s16), buffer_sizeof(buffer_f16), buffer_sizeof(buffer_u32), buffer_sizeof(buffer_f64), buffer_sizeof(buffer_u64), buffer_sizeof(buffer_bool)]; });
    gmt_check("buffer.sizeof_string", function() { return buffer_sizeof(buffer_string); });
    gmt_check("buffer.info", function() { var _b = buffer_create(10, buffer_grow, 4); return [buffer_exists(_b), buffer_get_size(_b), buffer_get_type(_b) == buffer_grow, buffer_get_alignment(_b), buffer_tell(_b)]; });
    gmt_check("buffer.constants", function() { return [buffer_fixed, buffer_grow, buffer_wrap, buffer_fast, buffer_u8, buffer_s8, buffer_u16, buffer_s16, buffer_u32, buffer_s32, buffer_f16, buffer_f32, buffer_f64, buffer_bool, buffer_string, buffer_u64, buffer_text]; });
    gmt_check("buffer.starts_zeroed", function() { return gmt_buffer_bytes(buffer_create(4, buffer_fixed, 1)); });
    gmt_check("buffer.bytes", function() { var _b = buffer_create(8, buffer_fixed, 1); buffer_write(_b, buffer_u16, 258); buffer_write(_b, buffer_s16, -2); buffer_write(_b, buffer_f32, 1); return gmt_buffer_bytes(_b); });
    gmt_check("buffer.alignment", function() { var _b = buffer_create(16, buffer_fixed, 4); buffer_write(_b, buffer_u8, 1); buffer_write(_b, buffer_u8, 2); buffer_write(_b, buffer_u16, 3); return [buffer_tell(_b), gmt_buffer_bytes(_b)]; });
    gmt_check("buffer.grow", function() { var _b = buffer_create(2, buffer_grow, 1); repeat (3) buffer_write(_b, buffer_u8, 7); return [buffer_tell(_b), buffer_get_size(_b)]; });
    gmt_check("buffer.grow_a_lot", function() { var _b = buffer_create(1, buffer_grow, 1); buffer_write(_b, buffer_string, string_repeat("a", 100)); return [buffer_tell(_b), buffer_get_size(_b)]; });
    gmt_check("buffer.wrap", function() { var _b = buffer_create(3, buffer_wrap, 1); for (var _i = 1; _i <= 5; _i++) buffer_write(_b, buffer_u8, _i); return [buffer_tell(_b), gmt_buffer_bytes(_b)]; });
    gmt_check("buffer.fixed_full", function() { var _b = buffer_create(2, buffer_fixed, 1); repeat (3) buffer_write(_b, buffer_u8, 7); return [buffer_tell(_b), buffer_get_size(_b)]; });
    gmt_check("buffer.read_past_end", function() { var _b = buffer_create(1, buffer_fixed, 1); buffer_read(_b, buffer_u8); return buffer_read(_b, buffer_u8); });
    gmt_check("buffer.read_string_unterminated", function() { var _b = gmt_buffer_of("abc"); buffer_seek(_b, buffer_seek_start, 0); return [buffer_read(_b, buffer_string), buffer_tell(_b)]; });
    gmt_check("buffer.read_text_middle", function() { var _b = gmt_buffer_of("abc"); buffer_seek(_b, buffer_seek_start, 1); return [buffer_read(_b, buffer_text), buffer_tell(_b)]; });
    gmt_check("buffer.seek", function() {
        var _b = buffer_create(10, buffer_fixed, 1);
        return [buffer_seek(_b, buffer_seek_start, 4), buffer_seek(_b, buffer_seek_relative, 3), buffer_seek(_b, buffer_seek_relative, -2), buffer_seek(_b, buffer_seek_end, 0), buffer_seek(_b, buffer_seek_end, 2), buffer_seek(_b, buffer_seek_end, -2)];
    });
    gmt_check("buffer.seek_outside", function() { var _b = buffer_create(10, buffer_fixed, 1); buffer_seek(_b, buffer_seek_start, 99); var _far = buffer_tell(_b); buffer_seek(_b, buffer_seek_start, -5); return [_far, buffer_tell(_b)]; });
    gmt_check("buffer.poke_peek", function() { var _b = buffer_create(6, buffer_fixed, 1); buffer_poke(_b, 1, buffer_u16, 513); return [buffer_peek(_b, 1, buffer_u16), buffer_peek(_b, 2, buffer_u8), buffer_tell(_b)]; });
    gmt_check("buffer.poke_outside", function() { var _b = buffer_create(2, buffer_fixed, 1); buffer_poke(_b, 5, buffer_u8, 1); return gmt_buffer_bytes(_b); });
    gmt_check("buffer.peek_outside", function() { var _b = buffer_create(2, buffer_fixed, 1); return buffer_peek(_b, 5, buffer_u8); });
    gmt_check("buffer.fill", function() { var _b = buffer_create(6, buffer_fixed, 1); buffer_fill(_b, 1, buffer_u16, 258, 4); return gmt_buffer_bytes(_b); });
    gmt_check("buffer.fill_past_end", function() { var _b = buffer_create(3, buffer_fixed, 1); buffer_fill(_b, 0, buffer_u8, 9, 99); return gmt_buffer_bytes(_b); });
    gmt_check("buffer.resize", function() { var _b = gmt_buffer_of("abc"); buffer_resize(_b, 5); var _up = gmt_buffer_bytes(_b); buffer_resize(_b, 2); return [_up, gmt_buffer_bytes(_b), buffer_tell(_b)]; });
    gmt_check("buffer.copy", function() { var _a = gmt_buffer_of("abcd"), _b = buffer_create(4, buffer_fixed, 1); buffer_copy(_a, 1, 2, _b, 1); return gmt_buffer_bytes(_b); });
    gmt_check("buffer.copy_past_end", function() { var _a = gmt_buffer_of("abcd"), _b = buffer_create(3, buffer_fixed, 1); buffer_copy(_a, 0, 4, _b, 1); return gmt_buffer_bytes(_b); });
    gmt_check("buffer.copy_grows", function() { var _a = gmt_buffer_of("abcd"), _b = buffer_create(1, buffer_grow, 1); buffer_copy(_a, 0, 4, _b, 2); return [buffer_get_size(_b) >= 6, buffer_peek(_b, 5, buffer_u8)]; });
    gmt_check("buffer.hashes", function() { var _b = gmt_buffer_of("héllo"); return [buffer_md5(_b, 0, 6), buffer_sha1(_b, 0, 6), buffer_crc32(_b, 0, 6), buffer_md5(_b, 1, 2), buffer_crc32(_b, 1, 2)]; });
    gmt_check("buffer.base64", function() {
        var _b = gmt_buffer_of("héllo"), _d = buffer_base64_decode("YWJj");
        return [buffer_base64_encode(_b, 0, 6), buffer_base64_encode(_b, 3, 2), buffer_get_size(_d), gmt_buffer_bytes(_d), buffer_get_type(_d), buffer_get_alignment(_d)];
    });
    gmt_check("buffer.base64_ext", function() { var _b = buffer_create(6, buffer_fixed, 1); buffer_base64_decode_ext(_b, "YWJj", 2); return gmt_buffer_bytes(_b); });
    gmt_check("buffer.compress", function() {
        var _b = gmt_buffer_of(string_repeat("abc", 50)), _c = buffer_compress(_b, 0, 150), _d = buffer_decompress(_c);
        return [buffer_get_size(_c) < 150, buffer_peek(_c, 0, buffer_u8), buffer_get_size(_d), buffer_md5(_d, 0, 150) == buffer_md5(_b, 0, 150)];
    });
    gmt_check("buffer.decompress_garbage", function() { return buffer_decompress(gmt_buffer_of("not compressed")); });
    gmt_check("buffer.files", function() {
        buffer_save(gmt_buffer_of("abcdef"), "gmtest_a.bin");
        buffer_save_ext(gmt_buffer_of("abcdef"), "gmtest_b.bin", 1, 3);
        var _a = buffer_load("gmtest_a.bin"), _b = buffer_load("gmtest_b.bin");
        var _c = buffer_create(5, buffer_fixed, 1), _d = buffer_create(5, buffer_fixed, 1);
        buffer_load_ext(_c, "gmtest_b.bin", 1);
        buffer_load_partial(_d, "gmtest_a.bin", 2, 3, 1);
        file_delete("gmtest_a.bin");
        file_delete("gmtest_b.bin");
        return [gmt_buffer_bytes(_a), gmt_buffer_bytes(_b), gmt_buffer_bytes(_c), gmt_buffer_bytes(_d), buffer_get_type(_a), buffer_get_alignment(_a), buffer_tell(_a)];
    });
    gmt_check("buffer.load_missing", function() { return buffer_load("gmtest_no_such_file.bin"); });
    gmt_check("buffer.deleted", function() { var _b = buffer_create(1, buffer_fixed, 1); buffer_delete(_b); return [buffer_exists(_b), buffer_exists(-1), buffer_exists(98765)]; });
    gmt_check("buffer.use_deleted", function() { var _b = buffer_create(1, buffer_fixed, 1); buffer_delete(_b); return buffer_get_size(_b); });
    gmt_check("buffer.zero_size", function() { return buffer_get_size(buffer_create(0, buffer_fixed, 1)); });
}
