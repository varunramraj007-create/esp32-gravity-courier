/* test_script.c - the input-script format used by solutions and the player. */
#include "test_util.h"
#include "script.h"
#include "buttons.h"

static void test_parse(void)
{
    step_t s[8];
    int n = script_parse("40 R\n1 RA\n20 -\n# a comment\n\n5 UDLRABS\n10 L # walk\n", s, 8);
    CHECK_INT(n, 5);
    CHECK_INT(s[0].ticks, 40);  CHECK_INT(s[0].buttons, BTN_RIGHT);
    CHECK_INT(s[1].ticks, 1);   CHECK_INT(s[1].buttons, BTN_RIGHT | BTN_A);
    CHECK_INT(s[2].ticks, 20);  CHECK_INT(s[2].buttons, 0);
    CHECK_INT(s[3].buttons, BTN_UP | BTN_DOWN | BTN_LEFT | BTN_RIGHT | BTN_A | BTN_B | BTN_START);
    CHECK_INT(s[4].ticks, 10);  CHECK_INT(s[4].buttons, BTN_LEFT);
    CHECK_INT(script_total_ticks(s, n), 40 + 1 + 20 + 5 + 10);
}

static void test_crlf_and_spaces(void)
{
    step_t s[4];
    CHECK_INT(script_parse("  3   R \r\n\t7 -\r\n", s, 4), 2);
    CHECK_INT(s[1].ticks, 7);
}

static void test_errors(void)
{
    step_t s[2];
    CHECK_INT(script_parse("10 R\n5 X\n", s, 2), -1);
    CHECK_INT(script_error_line(), 2);
    CHECK_INT(script_parse("abc\n", s, 2), -1);
    CHECK_INT(script_error_line(), 1);
    CHECK_INT(script_parse("0 R\n", s, 2), -1);          /* ticks must be >= 1 */
    CHECK_INT(script_parse("70000 R\n", s, 2), -1);      /* too long for one step */
    CHECK_INT(script_parse("10\n", s, 2), -1);           /* buttons missing */
    CHECK_INT(script_error_line(), 1);
    CHECK_INT(script_parse("1 R\n1 L\n1 A\n", s, 2), -1); /* too many steps */
    CHECK_INT(script_error_line(), 3);
    CHECK_INT(script_parse("", s, 2), 0);
}

static void test_button_at(void)
{
    step_t s[3];
    int n = script_parse("2 R\n3 -\n1 A\n", s, 3);
    CHECK_INT(script_buttons_at(s, n, 0), BTN_RIGHT);
    CHECK_INT(script_buttons_at(s, n, 1), BTN_RIGHT);
    CHECK_INT(script_buttons_at(s, n, 2), 0);
    CHECK_INT(script_buttons_at(s, n, 5), BTN_A);
    CHECK_INT(script_buttons_at(s, n, 6), 0);              /* past the end */
}

int main(void)
{
    test_parse();
    test_crlf_and_spaces();
    test_errors();
    test_button_at();
    return TEST_REPORT("test_script");
}
