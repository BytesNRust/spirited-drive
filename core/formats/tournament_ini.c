/* port: see tournament_ini.h. */
#include "formats/tournament_ini.h"
#include "formats/text_bom.h"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

enum { KEY_NAME, KEY_CARS, KEY_ORDER, KEY_CAR_CHANGE, KEY_CONDITIONS, KEY_RACE, KEY_COUNT };
static const char *const KEYS[KEY_COUNT] = { "name", "cars", "order", "car_change", "conditions", "race" };

static int refuse(char *why, size_t cap, const char *format, ...) __attribute__((format(printf, 3, 4)));
static int refuse(char *why, size_t cap, const char *format, ...)
{
    if (why != NULL && cap > 0) {
        va_list ap;
        va_start(ap, format);
        vsnprintf(why, cap, format, ap);
        va_end(ap);
    }
    return 0;
}

static const char *const ORDERS[] = { "free", "fixed" };
static const char *const CHANGES[] = { "free", "locked" };
static const char *const CONDITIONS[] = { "fixed", "free" };
static const char *const TIMES[] = { "day", "dawn", "dusk", "night" };
static const char *const WEATHERS[] = { "clear", "fog", "rain", "storm" };

/* `s` .. `e` without the spaces round it */
static void trim(const char **s, const char **e)
{
    while (*s < *e && (**s == ' ' || **s == '\t')) (*s)++;
    while (*e > *s && ((*e)[-1] == ' ' || (*e)[-1] == '\t' || (*e)[-1] == '\r')) (*e)--;
}

static int is(const char *s, const char *e, const char *word)
{
    const size_t n = strlen(word);
    return (size_t)(e - s) == n && memcmp(s, word, n) == 0;
}

/* `s` .. `e` as a piece's id into `out` (MOD_INI_ID_MAX + 1 bytes): a mod's id and not "original" */
static int take_id(const char *s, const char *e, char *out)
{
    const size_t n = (size_t)(e - s);
    if (n == 0 || n > MOD_INI_ID_MAX) return 0;
    memcpy(out, s, n), out[n] = '\0';
    return mod_ini_id_ok(out) && strcmp(out, "original") != 0;
}

/* the value `s` .. `e` as one of `words`, its number into `out` */
static int take_word(const char *s, const char *e, const char *const *words, int count, int *out)
{
    for (int i = 0; i < count; i++)
        if (is(s, e, words[i])) return *out = i, 1;
    return 0;
}

static int take_cars(const char *s, const char *e, TournamentIni *out, char *why, size_t cap)
{
    for (const char *p = s; p < e;) {
        const char *comma = memchr(p, ',', (size_t)(e - p));
        const char *is_ = p, *ie = comma != NULL ? comma : e;
        trim(&is_, &ie);
        if (is_ < ie) {
            char id[MOD_INI_ID_MAX + 1];
            if (!take_id(is_, ie, id)) return refuse(why, cap, "tournament: cars: an entry is not a car's id");
            for (int k = 0; k < out->cars; k++)
                if (strcmp(out->car[k], id) == 0) return refuse(why, cap, "tournament: cars names %s twice", id);
            if (out->cars == TOURNAMENT_CARS_MAX) return refuse(why, cap, "tournament: more than %d cars", TOURNAMENT_CARS_MAX);
            strcpy(out->car[out->cars++], id);
        }
        p = comma != NULL ? comma + 1 : e;
    }
    return 1;
}

/* one condition of a race, the word `s` .. `e` */
static int take_condition(const char *s, const char *e, TournamentRace *r)
{
    if (is(s, e, "mirror")) return r->mirror = 1, 1;
    if (is(s, e, "reverse")) return r->reverse = 1, 1;
    if (is(s, e, "rally")) return r->rally = 1, 1;
    const char *eq = memchr(s, '=', (size_t)(e - s));
    if (eq == NULL) return 0;
    const char *v = eq + 1;
    int n = 0;
    if (is(s, eq, "time")) {
        if (!take_word(v, e, TIMES, 4, &n)) return 0;
        return r->time = (TournamentTime)n, 1;
    }
    if (is(s, eq, "weather")) {
        if (!take_word(v, e, WEATHERS, 4, &n)) return 0;
        return r->weather = (TournamentWeather)n, 1;
    }
    if (!is(s, eq, "laps") || v == e) return 0;
    for (const char *p = v; p < e; p++) {
        if (*p < '0' || *p > '9') return 0;
        n = n * 10 + (*p - '0');
        if (n > TOURNAMENT_LAPS_MAX) return 0;
    }
    return n > 0 ? (r->laps = n, 1) : 0;
}

static int take_race(const char *s, const char *e, TournamentIni *out, char *why, size_t cap)
{
    if (out->races == TOURNAMENT_RACES_MAX) return refuse(why, cap, "tournament: more than %d races", TOURNAMENT_RACES_MAX);
    TournamentRace r;
    memset(&r, 0, sizeof r);
    int word = 0;
    for (const char *p = s; p < e; word++) {
        const char *end = p;
        while (end < e && *end != ' ' && *end != '\t') end++;
        if (word == 0 ? !take_id(p, end, r.track) : !take_condition(p, end, &r))
            return refuse(why, cap, "tournament: race %d: word %d is not %s", out->races + 1, word + 1,
                          word == 0 ? "a track's id" : "a condition");
        p = end;
        while (p < e && (*p == ' ' || *p == '\t')) p++;
    }
    if (word == 0) return refuse(why, cap, "tournament: race %d has no track", out->races + 1);
    for (int k = 0; k < out->races; k++)
        if (strcmp(out->race[k].track, r.track) == 0) return refuse(why, cap, "tournament: %s is raced twice", r.track);
    out->race[out->races++] = r;
    return 1;
}

static int take_name(const char *s, const char *e, TournamentIni *out, char *why, size_t cap)
{
    const size_t n = (size_t)(e - s);
    int printable = n > 0 && n <= TOURNAMENT_NAME_MAX;
    for (size_t i = 0; printable && i < n; i++) printable = (unsigned char)s[i] >= 0x20 && (unsigned char)s[i] <= 0x7e;
    if (!printable) return refuse(why, cap, "tournament: the name is 1 to %d characters of printable ASCII", TOURNAMENT_NAME_MAX);
    memcpy(out->name, s, n), out->name[n] = '\0';
    return 1;
}

/* one `key=value` line into `out`; 0 with `why` set when it is refused */
static int take_line(const char *line, const char *end, TournamentIni *out, int seen[KEY_COUNT], char *why, size_t cap)
{
    const char *eq = memchr(line, '=', (size_t)(end - line));
    if (eq == NULL) return refuse(why, cap, "tournament: a line has no '='");
    const char *ks = line, *ke = eq, *vs = eq + 1, *ve = end;
    trim(&ks, &ke), trim(&vs, &ve);
    int key = 0;
    if (!take_word(ks, ke, KEYS, KEY_COUNT, &key)) return 1;   /* a key of a later version */
    if (key != KEY_RACE && seen[key]) return refuse(why, cap, "tournament: %s is given twice", KEYS[key]);
    seen[key] = 1;
    switch (key) {
    case KEY_NAME: return take_name(vs, ve, out, why, cap);
    case KEY_CARS: return take_cars(vs, ve, out, why, cap);
    case KEY_ORDER:
        return take_word(vs, ve, ORDERS, 2, &out->order_fixed) ? 1 : refuse(why, cap, "tournament: order is free or fixed");
    case KEY_CAR_CHANGE:
        return take_word(vs, ve, CHANGES, 2, &out->car_locked) ? 1 : refuse(why, cap, "tournament: car_change is free or locked");
    case KEY_CONDITIONS:
        return take_word(vs, ve, CONDITIONS, 2, &out->conditions_free) ? 1 : refuse(why, cap, "tournament: conditions is fixed or free");
    default: return take_race(vs, ve, out, why, cap);
    }
}

int tournament_ini_parse(const uint8_t *text, size_t size, TournamentIni *out, char *why, size_t why_cap)
{
    memset(out, 0, sizeof *out);
    if (why != NULL && why_cap > 0) why[0] = '\0';
    if (text == NULL) return refuse(why, why_cap, "tournament: no file");
    if (text_is_utf16(text, size)) return refuse(why, why_cap, "tournament: the file is UTF-16: save it as UTF-8");
    text = text_skip_bom(text, &size);
    if (size > TOURNAMENT_MAX_SIZE) return refuse(why, why_cap, "tournament: the file is larger than %d bytes", TOURNAMENT_MAX_SIZE);
    if (memchr(text, '\0', size) != NULL) return refuse(why, why_cap, "tournament: the file is not text");
    int seen[KEY_COUNT] = { 0 };
    const char *p = (const char *)text, *end = p + size;
    while (p < end) {
        const char *nl = memchr(p, '\n', (size_t)(end - p));
        const char *s = p, *e = nl != NULL ? nl : end;
        trim(&s, &e);
        if (s < e && *s != '#' && !take_line(s, e, out, seen, why, why_cap)) return memset(out, 0, sizeof *out), 0;
        p = nl != NULL ? nl + 1 : end;
    }
    if (!seen[KEY_NAME] || !seen[KEY_RACE]) {
        memset(out, 0, sizeof *out);
        return refuse(why, why_cap, "tournament: the file has no %s", !seen[KEY_NAME] ? "name" : "race");
    }
    return 1;
}

/* printf onto `out` at `*at`; 0 when it does not fit */
static int add(char *out, size_t cap, size_t *at, const char *format, ...) __attribute__((format(printf, 4, 5)));
static int add(char *out, size_t cap, size_t *at, const char *format, ...)
{
    va_list ap;
    va_start(ap, format);
    const int n = vsnprintf(out + *at, cap - *at, format, ap);
    va_end(ap);
    if (n < 0 || (size_t)n >= cap - *at) return 0;
    *at += (size_t)n;
    return 1;
}

static int add_race(char *out, size_t cap, size_t *at, const TournamentRace *r)
{
    int ok = add(out, cap, at, "race=%s", r->track);
    if (r->time != TOURNAMENT_DAY) ok = ok && add(out, cap, at, " time=%s", TIMES[r->time]);
    if (r->weather != TOURNAMENT_CLEAR) ok = ok && add(out, cap, at, " weather=%s", WEATHERS[r->weather]);
    if (r->laps != 0) ok = ok && add(out, cap, at, " laps=%d", r->laps);
    return ok && add(out, cap, at, "%s%s%s\n", r->mirror ? " mirror" : "", r->reverse ? " reverse" : "", r->rally ? " rally" : "");
}

int tournament_ini_format(const TournamentIni *t, char *out, size_t cap)
{
    if (cap == 0) return 0;
    size_t at = 0;
    int ok = add(out, cap, &at, "name=%s\n", t->name);
    for (int i = 0; ok && i < t->cars; i++)
        ok = add(out, cap, &at, "%s%s%s", i == 0 ? "cars=" : ",", t->car[i], i == t->cars - 1 ? "\n" : "");
    if (t->order_fixed) ok = ok && add(out, cap, &at, "order=%s\n", ORDERS[1]);
    if (t->car_locked) ok = ok && add(out, cap, &at, "car_change=%s\n", CHANGES[1]);
    if (t->conditions_free) ok = ok && add(out, cap, &at, "conditions=%s\n", CONDITIONS[1]);
    for (int i = 0; ok && i < t->races; i++) ok = add_race(out, cap, &at, &t->race[i]);
    if (!ok) return out[0] = '\0', 0;
    return (int)at;
}
