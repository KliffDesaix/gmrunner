// Text, ini and binary files, directories and file names.
function gmt_write_file(_name, _text) {
    var _b = buffer_create(string_byte_length(_text), buffer_fixed, 1);
    buffer_write(_b, buffer_text, _text);
    buffer_save(_b, _name);
    buffer_delete(_b);
}

function gmt_files() {
    gmt_check("text.lines", function() {
        gmt_write_file("gmtest_t.txt", "one\ntwo words\r\n\nlast");
        var _f = file_text_open_read("gmtest_t.txt"), _a = [];
        while (!file_text_eof(_f)) { array_push(_a, file_text_read_string(_f)); file_text_readln(_f); }
        file_text_close(_f);
        return _a;
    });
    gmt_check("text.readln", function() { var _f = file_text_open_read("gmtest_t.txt"), _a = file_text_readln(_f), _b = file_text_readln(_f); file_text_close(_f); return [string_replace_all(_a, "\n", "<n>"), string_replace_all(string_replace_all(_b, "\n", "<n>"), "\r", "<r>")]; });
    gmt_check("text.numbers", function() {
        gmt_write_file("gmtest_t.txt", "12 -3.5\n7abc 1e2\nx");
        var _f = file_text_open_read("gmtest_t.txt"), _a = [];
        array_push(_a, file_text_read_real(_f));
        array_push(_a, file_text_read_real(_f));
        array_push(_a, file_text_eoln(_f));
        file_text_readln(_f);
        array_push(_a, file_text_read_real(_f));
        array_push(_a, file_text_read_string(_f));
        file_text_readln(_f);
        array_push(_a, file_text_read_real(_f));
        file_text_close(_f);
        return _a;
    });
    gmt_check("text.write", function() {
        var _f = file_text_open_write("gmtest_t.txt");
        file_text_write_real(_f, 12.5);
        file_text_write_real(_f, 3);
        file_text_write_string(_f, "é");
        file_text_writeln(_f);
        file_text_close(_f);
        _f = file_text_open_append("gmtest_t.txt");
        file_text_write_string(_f, "more");
        file_text_close(_f);
        return gmt_buffer_bytes(buffer_load("gmtest_t.txt"));
    });
    gmt_check("text.from_string", function() { var _f = file_text_open_from_string("a\nb"), _a = file_text_read_string(_f); file_text_readln(_f); var _b = file_text_read_string(_f), _e = file_text_eof(_f); file_text_close(_f); return [_a, _b, _e]; });
    gmt_check("text.missing", function() { return file_text_open_read("gmtest_no_such_file.txt"); });
    gmt_check("text.read_past_end", function() { gmt_write_file("gmtest_t.txt", "a"); var _f = file_text_open_read("gmtest_t.txt"), _a = file_text_read_string(_f); file_text_readln(_f); var _b = file_text_read_string(_f), _c = file_text_read_real(_f), _d = file_text_eof(_f); file_text_close(_f); return [_a, _b, _c, _d]; });

    gmt_check("ini.write_read", function() {
        ini_open("gmtest.ini");
        ini_write_string("s", "text", "a b=c");
        ini_write_real("s", "num", 1.5);
        ini_write_real("other", "n", 3);
        var _r = [ini_read_string("s", "text", "none"), ini_read_real("s", "num", -1), ini_read_string("s", "num", ""), ini_read_real("s", "missing", -1), ini_read_string("none", "x", "def"), ini_read_real("s", "text", 7),
                  ini_section_exists("s"), ini_section_exists("S"), ini_key_exists("s", "num"), ini_key_exists("s", "Num")];
        ini_close();
        return _r;
    });
    gmt_check("ini.file", function() { return string_replace_all(string_replace_all(gmt_file_text("gmtest.ini"), "\r", "<r>"), "\n", "<n>"); });
    gmt_check("ini.delete", function() { ini_open("gmtest.ini"); ini_key_delete("s", "num"); ini_section_delete("other"); var _r = [ini_key_exists("s", "num"), ini_key_exists("s", "text"), ini_section_exists("other")]; ini_close(); return _r; });
    gmt_check("ini.parse", function() {
        ini_open_from_string("top=0\n[a]\nplain = hello world \nquoted=\"  x y \"\nempty=\n; comment=1\nnum=\"12.5\"\n# hash=2\ntrail=5 ; note\ndup=1\ndup=2\n[ b ]\nk=v\n[a]\nlate=9");
        var _r = [];
        for (var _i = 0; _i < 9; _i++) array_push(_r, ini_read_string("a", array_get(["plain", "quoted", "empty", "num", "trail", "dup", "late", "# hash", "comment"], _i), "none"));
        array_push(_r, ini_read_string("b", "k", "none"), ini_read_string(" b ", "k", "none"), ini_read_real("a", "num", -1), ini_read_string("", "top", "none"));
        ini_close();
        return _r;
    });
    gmt_check("ini.close_returns", function() { ini_open_from_string("[a]\nx=1"); ini_write_string("a", "y", "z"); return string_replace_all(string_replace_all(ini_close(), "\r", "<r>"), "\n", "<n>"); });
    gmt_check("ini.quotes", function() { ini_open_from_string(""); ini_write_string("a", "q", "say \"hi\""); var _r = ini_read_string("a", "q", "none"); ini_close(); return _r; });

    gmt_check("bin.write_read", function() {
        var _f = file_bin_open("gmtest.bin", 1);
        file_bin_write_byte(_f, 65); file_bin_write_byte(_f, 300); file_bin_write_byte(_f, 255);
        file_bin_close(_f);
        _f = file_bin_open("gmtest.bin", 0);
        var _r = [file_bin_size(_f)];
        array_push(_r, file_bin_read_byte(_f), file_bin_position(_f));
        file_bin_seek(_f, 2);
        array_push(_r, file_bin_read_byte(_f), file_bin_position(_f));
        file_bin_close(_f);
        return _r;
    });
    gmt_check("bin.modify", function() {
        var _f = file_bin_open("gmtest.bin", 2);
        file_bin_seek(_f, 1);
        file_bin_write_byte(_f, 7);
        file_bin_close(_f);
        return gmt_buffer_bytes(buffer_load("gmtest.bin"));
    });

    gmt_check("file.copy_rename", function() {
        gmt_write_file("gmtest_a.txt", "abc");
        var _r = [file_exists("gmtest_a.txt")];
        file_copy("gmtest_a.txt", "gmtest_b.txt");
        file_rename("gmtest_a.txt", "gmtest_c.txt");
        array_push(_r, file_exists("gmtest_a.txt"), file_exists("gmtest_b.txt"), file_exists("gmtest_c.txt"));
        file_delete("gmtest_b.txt");
        file_delete("gmtest_c.txt");
        array_push(_r, file_exists("gmtest_b.txt"));
        return _r;
    });
    gmt_check("file.delete_returns", function() { gmt_write_file("gmtest_a.txt", "abc"); var _a = file_delete("gmtest_a.txt"), _b = file_delete("gmtest_a.txt"); return [_a, _b]; });
    gmt_check("dir.create", function() {
        directory_create("gmtest_dir");
        gmt_write_file("gmtest_dir/x.txt", "1");
        gmt_write_file("gmtest_dir/y.txt", "2");
        var _r = [directory_exists("gmtest_dir"), file_exists("gmtest_dir/x.txt"), file_exists("gmtest_dir")], _found = [];
        for (var _n = file_find_first("gmtest_dir/*.txt", 0); _n != ""; _n = file_find_next()) array_push(_found, _n);
        file_find_close();
        array_sort(_found, true);
        array_push(_r, _found);
        directory_destroy("gmtest_dir");
        array_push(_r, directory_exists("gmtest_dir"));
        return _r;
    });
    gmt_check("file.find_none", function() { var _n = file_find_first("gmtest_nothing*.zzz", 0); file_find_close(); return _n; });
    gmt_check("name.parts", function() { var _n = gmt_v("some/dir/file.tar.gz"); return [filename_name(_n), filename_path(_n), filename_dir(_n), filename_ext(_n), filename_change_ext(_n, ".txt"), filename_drive(_n)]; });
    gmt_check("name.parts_windows", function() { var _n = gmt_v("C:\\dir\\file.txt"); return [filename_name(_n), filename_path(_n), filename_dir(_n), filename_ext(_n), filename_drive(_n)]; });
    gmt_check("name.parts_bare", function() { var _n = gmt_v("file"); return [filename_name(_n), filename_path(_n), filename_dir(_n), filename_ext(_n), filename_change_ext(_n, ".txt")]; });
    file_delete("gmtest_t.txt");
    file_delete("gmtest.ini");
    file_delete("gmtest.bin");
}

function gmt_file_text(_name) {
    var _b = buffer_load(_name), _s = buffer_read(_b, buffer_text);
    buffer_delete(_b);
    return _s;
}
