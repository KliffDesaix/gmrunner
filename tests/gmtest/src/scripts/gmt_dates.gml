// Dates, in UTC. (The strings of dates depend on the computer's settings and aren't tested.)
function gmt_date(_y, _mo, _d, _h, _mi, _s) { return date_create_datetime(_y, _mo, _d, _h, _mi, _s); }

// A date as numbers: "2024 2 29 13 5 59".
function gmt_date_parts(_d) {
    return string_join(" ", date_get_year(_d), date_get_month(_d), date_get_day(_d), date_get_hour(_d), date_get_minute(_d), date_get_second(_d));
}

function gmt_dates() {
    date_set_timezone(timezone_utc);
    gmt_check("date.number", function() { return gmt_nums([gmt_date(2024, 2, 29, 12, 0, 0), gmt_date(1970, 1, 1, 0, 0, 0), gmt_date(1999, 12, 31, 23, 59, 59)]); });
    gmt_check("date.parts", function() { return [gmt_date_parts(gmt_date(2024, 2, 29, 13, 5, 59)), gmt_date_parts(gmt_date(1980, 1, 1, 0, 0, 0))]; });
    gmt_check("date.of_year", function() { var _d = gmt_date(2024, 3, 1, 13, 5, 59); return [date_get_day_of_year(_d), date_get_hour_of_year(_d), date_get_minute_of_year(_d), date_get_second_of_year(_d), date_get_weekday(_d)]; });
    gmt_check("date.week", function() { return [date_get_week(gmt_date(2024, 1, 1, 0, 0, 0)), date_get_week(gmt_date(2024, 3, 1, 0, 0, 0)), date_get_week(gmt_date(2023, 12, 31, 0, 0, 0))]; });
    gmt_check("date.weekdays", function() { return [date_get_weekday(gmt_date(2024, 6, 2, 0, 0, 0)), date_get_weekday(gmt_date(2024, 6, 3, 0, 0, 0)), date_get_weekday(gmt_date(2024, 6, 8, 0, 0, 0))]; });
    gmt_check("date.month_info", function() { return [date_days_in_month(gmt_date(2024, 2, 1, 0, 0, 0)), date_days_in_month(gmt_date(2023, 2, 1, 0, 0, 0)), date_days_in_year(gmt_date(2024, 1, 1, 0, 0, 0)), date_leap_year(gmt_date(2024, 1, 1, 0, 0, 0)), date_leap_year(gmt_date(1900, 1, 1, 0, 0, 0)), date_leap_year(gmt_date(2000, 1, 1, 0, 0, 0))]; });
    gmt_check("date.valid", function() { return [date_valid_datetime(2024, 2, 29, 0, 0, 0), date_valid_datetime(2023, 2, 29, 0, 0, 0), date_valid_datetime(2024, 13, 1, 0, 0, 0), date_valid_datetime(2024, 1, 1, 24, 0, 0), date_valid_datetime(2024, 1, 1, 23, 59, 60)]; });
    gmt_check("date.inc", function() {
        var _d = gmt_date(2024, 1, 31, 23, 59, 59);
        return [gmt_date_parts(date_inc_second(_d, 1)), gmt_date_parts(date_inc_minute(_d, 1)), gmt_date_parts(date_inc_hour(_d, 1)), gmt_date_parts(date_inc_day(_d, 1)), gmt_date_parts(date_inc_week(_d, -1))];
    });
    gmt_check("date.inc_month", function() { var _d = gmt_date(2024, 1, 31, 1, 2, 3); return [gmt_date_parts(date_inc_month(_d, 1)), gmt_date_parts(date_inc_month(_d, 13)), gmt_date_parts(date_inc_month(_d, -1))]; });
    gmt_check("date.inc_year", function() { return [gmt_date_parts(date_inc_year(gmt_date(2024, 2, 29, 1, 2, 3), 1)), gmt_date_parts(date_inc_year(gmt_date(2024, 5, 6, 1, 2, 3), -4))]; });
    gmt_check("date.compare", function() {
        var _a = gmt_date(2024, 1, 1, 5, 0, 0), _b = gmt_date(2024, 1, 2, 3, 0, 0);
        return [date_compare_datetime(_a, _b), date_compare_datetime(_b, _a), date_compare_datetime(_a, _a), date_compare_date(_a, _b), date_compare_time(_a, _b)];
    });
    gmt_check("date.spans", function() {
        var _a = gmt_date(2023, 1, 1, 0, 0, 0), _b = gmt_date(2024, 3, 2, 12, 0, 0);
        return gmt_nums([date_year_span(_a, _b), date_month_span(_a, _b), date_week_span(_a, _b), date_day_span(_a, _b), date_hour_span(_a, _b), date_minute_span(_a, _b), date_second_span(_b, _a)]);
    });
    gmt_check("date.split", function() { var _d = gmt_date(2024, 1, 1, 6, 0, 0); return gmt_nums([date_date_of(_d), date_time_of(_d)]); });
    gmt_check("date.today", function() { return [date_is_today(date_current_datetime()), date_is_today(gmt_date(2001, 1, 1, 0, 0, 0)), date_get_timezone() == timezone_utc]; });
    date_set_timezone(timezone_local);
}
