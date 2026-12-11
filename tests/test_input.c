/* test_input.c - debounce, press edges and re-arming across screens. */
#include "test_util.h"
#include "input.h"
#include "buttons.h"

static void test_debounce(void)
{
    input_t in;
    input_init(&in);
    const uint8_t samples[] = { BTN_A, 0, BTN_A, BTN_A };
    for (unsigned i = 0; i < sizeof samples; i++) {
        input_update(&in, samples[i]);
        CHECK(!(input_held(&in) & BTN_A));       /* still bouncing */
    }
    input_update(&in, BTN_A);                    /* third stable sample */
    CHECK(input_held(&in) & BTN_A);
    CHECK(input_pressed(&in) & BTN_A);
    input_update(&in, BTN_A);
    CHECK(input_held(&in) & BTN_A);
    CHECK(!(input_pressed(&in) & BTN_A));        /* pressed lasts one tick */
}

static void test_release(void)
{
    input_t in;
    input_init(&in);
    for (int i = 0; i < 3; i++) input_update(&in, BTN_LEFT);
    CHECK(input_held(&in) & BTN_LEFT);
    for (int i = 0; i < 2; i++) input_update(&in, 0);
    CHECK(input_held(&in) & BTN_LEFT);           /* release is debounced too */
    input_update(&in, 0);
    CHECK(!(input_held(&in) & BTN_LEFT));
}

/* Review Focus 4: a button held through a screen change must not fire. */
static void test_rearm(void)
{
    input_t in;
    input_init(&in);
    for (int i = 0; i < 3; i++) input_update(&in, BTN_A);
    input_rearm(&in);
    int fired = 0;
    for (int i = 0; i < 10; i++) {
        input_update(&in, BTN_A);
        fired |= input_pressed(&in) & BTN_A;
    }
    CHECK(!fired);
    for (int i = 0; i < 3; i++) input_update(&in, 0);
    int count = 0;
    for (int i = 0; i < 5; i++) {
        input_update(&in, BTN_A);
        count += (input_pressed(&in) & BTN_A) ? 1 : 0;
    }
    CHECK_INT(count, 1);
}

int main(void)
{
    test_debounce();
    test_release();
    test_rearm();
    return TEST_REPORT("test_input");
}
