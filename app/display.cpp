#include "display.h"

#include "gpio.h"
#include "text_buffer.h"
#include "uart.h"

#include "board/f407/board.h"

#include <cstdint>
#include <initializer_list>

namespace {
constexpr uint32_t FSMC_BCR4 = 0xA0000018U;
constexpr uint32_t FSMC_BTR4 = 0xA000001CU;
constexpr uint32_t LCD_CMD = 0x6C000000U;
constexpr uint32_t LCD_DATA = 0x6C002000U; // FSMC_A12 selects the data register
constexpr uint16_t WIDTH = 240U;
constexpr uint16_t HEIGHT = 320U;

constexpr uint16_t BLACK = 0x0000U;
constexpr uint16_t WHITE = 0xFFFFU;
constexpr uint16_t GREEN = 0x07E0U;
constexpr uint16_t RED = 0xF800U;
constexpr uint16_t BLUE = 0x001FU;
constexpr uint16_t YELLOW = 0xFFE0U;

constexpr uint16_t DIGIT_W = 36U;
constexpr uint16_t DIGIT_H = 60U;
constexpr uint16_t DIGIT_THICKNESS = 6U;
constexpr uint16_t DIGIT_GAP = 8U;

struct PinRef {
    uint32_t port;
    unsigned pin;
};

// D0..D15, NOE (PD4), NWE (PD5), RS = FSMC_A12 (PG2), NE4 (PG12).
constexpr PinRef FSMC_PINS[] = {
    {gpio::PORT_D, 14}, {gpio::PORT_D, 15}, {gpio::PORT_D, 0},  {gpio::PORT_D, 1},
    {gpio::PORT_E, 7},  {gpio::PORT_E, 8},  {gpio::PORT_E, 9},  {gpio::PORT_E, 10},
    {gpio::PORT_E, 11}, {gpio::PORT_E, 12}, {gpio::PORT_E, 13}, {gpio::PORT_E, 14},
    {gpio::PORT_E, 15}, {gpio::PORT_D, 8},  {gpio::PORT_D, 9},  {gpio::PORT_D, 10},
    {gpio::PORT_D, 4},  {gpio::PORT_D, 5},  {gpio::PORT_G, 2},  {gpio::PORT_G, 12},
};

constexpr PinRef LCD_RESET = {gpio::PORT_G, 15};
constexpr PinRef LCD_BACKLIGHT = {gpio::PORT_F, 10};

// Segment bits: 0=a 1=b 2=c 3=d 4=e 5=f 6=g.
constexpr uint8_t SEGMENTS[10] = {0x3F, 0x06, 0x5B, 0x4F, 0x66, 0x6D, 0x7D, 0x07, 0x7F, 0x6F};

void write_cmd(uint16_t cmd)
{
    *reinterpret_cast<volatile uint16_t*>(LCD_CMD) = cmd;
}

void write_data(uint16_t data)
{
    *reinterpret_cast<volatile uint16_t*>(LCD_DATA) = data;
}

uint16_t read_data()
{
    return *reinterpret_cast<volatile uint16_t*>(LCD_DATA);
}

void command(uint16_t cmd, std::initializer_list<int> args)
{
    write_cmd(cmd);
    for (int arg : args) write_data(static_cast<uint16_t>(arg));
}

void set_window(uint16_t x1, uint16_t y1, uint16_t x2, uint16_t y2)
{
    command(0x2AU, {x1 >> 8, x1 & 0xFF, x2 >> 8, x2 & 0xFF});
    command(0x2BU, {y1 >> 8, y1 & 0xFF, y2 >> 8, y2 & 0xFF});
    write_cmd(0x2CU);
}

void fill_rect(uint16_t x, uint16_t y, uint16_t w, uint16_t h, uint16_t color)
{
    if (x >= WIDTH || y >= HEIGHT) return;
    if (x + w > WIDTH) w = static_cast<uint16_t>(WIDTH - x);
    if (y + h > HEIGHT) h = static_cast<uint16_t>(HEIGHT - y);
    if (w == 0U || h == 0U) return;
    set_window(x, y, static_cast<uint16_t>(x + w - 1U), static_cast<uint16_t>(y + h - 1U));
    uint32_t const count = static_cast<uint32_t>(w) * h;
    for (uint32_t i = 0; i < count; ++i) write_data(color);
}

void draw_digit(uint16_t x, uint16_t y, unsigned digit, uint16_t color)
{
    uint8_t const s = SEGMENTS[digit];
    uint16_t const w = DIGIT_W;
    uint16_t const h = DIGIT_H;
    uint16_t const t = DIGIT_THICKNESS;
    uint16_t const half = h / 2U;
    if ((s & 0x01U) != 0U) fill_rect(x + t, y, w - 2U * t, t, color);
    if ((s & 0x02U) != 0U) fill_rect(x + w - t, y + t, t, half - t, color);
    if ((s & 0x04U) != 0U) fill_rect(x + w - t, y + half, t, half - t, color);
    if ((s & 0x08U) != 0U) fill_rect(x + t, y + h - t, w - 2U * t, t, color);
    if ((s & 0x10U) != 0U) fill_rect(x, y + half, t, half - t, color);
    if ((s & 0x20U) != 0U) fill_rect(x, y + t, t, half - t, color);
    if ((s & 0x40U) != 0U) fill_rect(x + t, y + half - t / 2U, w - 2U * t, t, color);
}

void draw_number(uint16_t x, uint16_t y, uint32_t value, unsigned digits, uint16_t color)
{
    for (unsigned i = 0; i < digits; ++i) {
        unsigned const position = digits - 1U - i;
        draw_digit(static_cast<uint16_t>(x + position * (DIGIT_W + DIGIT_GAP)), y,
                   value % 10U, color);
        value /= 10U;
    }
}

// 5x7 glyphs, one byte per column, bit 0 = top row. Only the letters used by the hints.
struct Glyph {
    char c;
    uint8_t cols[5];
};

constexpr Glyph GLYPHS[] = {
    {' ', {0x00, 0x00, 0x00, 0x00, 0x00}}, {'A', {0x7E, 0x11, 0x11, 0x11, 0x7E}},
    {'B', {0x7F, 0x49, 0x49, 0x49, 0x36}}, {'E', {0x7F, 0x49, 0x49, 0x49, 0x41}},
    {'F', {0x7F, 0x09, 0x09, 0x09, 0x01}}, {'G', {0x3E, 0x41, 0x49, 0x49, 0x7A}},
    {'H', {0x7F, 0x08, 0x08, 0x08, 0x7F}}, {'I', {0x00, 0x41, 0x7F, 0x41, 0x00}},
    {'L', {0x7F, 0x40, 0x40, 0x40, 0x40}}, {'M', {0x7F, 0x02, 0x0C, 0x02, 0x7F}},
    {'O', {0x3E, 0x41, 0x41, 0x41, 0x3E}}, {'P', {0x7F, 0x09, 0x09, 0x09, 0x06}},
    {'R', {0x7F, 0x09, 0x19, 0x29, 0x46}}, {'T', {0x01, 0x01, 0x7F, 0x01, 0x01}},
    {'S', {0x46, 0x49, 0x49, 0x49, 0x31}}, {'W', {0x3F, 0x40, 0x38, 0x40, 0x3F}},
    {'D', {0x7F, 0x41, 0x41, 0x22, 0x1C}},
};

constexpr uint16_t TEXT_SCALE = 2U;
constexpr uint16_t TEXT_ADVANCE = 6U * TEXT_SCALE;

void draw_char(uint16_t x, uint16_t y, char c, uint16_t color)
{
    for (Glyph const& glyph : GLYPHS) {
        if (glyph.c != c) continue;
        for (uint16_t col = 0; col < 5U; ++col) {
            for (uint16_t row = 0; row < 7U; ++row) {
                if ((glyph.cols[col] >> row) & 1U) {
                    fill_rect(static_cast<uint16_t>(x + col * TEXT_SCALE),
                              static_cast<uint16_t>(y + row * TEXT_SCALE),
                              TEXT_SCALE, TEXT_SCALE, color);
                }
            }
        }
        return;
    }
}

void draw_text(uint16_t x, uint16_t y, char const* text, uint16_t color)
{
    for (; *text != '\0'; ++text) {
        draw_char(x, y, *text, color);
        x = static_cast<uint16_t>(x + TEXT_ADVANCE);
    }
}

void draw_button(uint16_t x, uint16_t y, uint16_t color, bool active, char const* label,
                 uint16_t text_color)
{
    constexpr uint16_t w = 105U;
    constexpr uint16_t h = 45U;
    if (active) fill_rect(x - 4U, y - 4U, w + 8U, h + 8U, WHITE);
    fill_rect(x, y, w, h, color);
    uint16_t length = 0;
    for (char const* p = label; *p != '\0'; ++p) ++length;
    uint16_t const text_w = static_cast<uint16_t>(length * TEXT_ADVANCE - TEXT_SCALE);
    uint16_t const text_h = static_cast<uint16_t>(7U * TEXT_SCALE);
    draw_text(static_cast<uint16_t>(x + (w - text_w) / 2U),
              static_cast<uint16_t>(y + (h - text_h) / 2U), label, text_color);
}

void configure_fsmc_pins()
{
    for (PinRef const& ref : FSMC_PINS) {
        gpio::configure(ref.port, ref.pin, gpio::Mode::Alternate, gpio::Pull::None, 12U);
    }
}

void reset_lcd()
{
    gpio::configure(LCD_RESET.port, LCD_RESET.pin, gpio::Mode::Output, gpio::Pull::None);
    gpio::configure(LCD_BACKLIGHT.port, LCD_BACKLIGHT.pin, gpio::Mode::Output, gpio::Pull::None);
    gpio::write(LCD_BACKLIGHT.port, LCD_BACKLIGHT.pin, false);
    gpio::write(LCD_RESET.port, LCD_RESET.pin, false);
    board_delay_ms(10);
    gpio::write(LCD_RESET.port, LCD_RESET.pin, true);
    board_delay_ms(120);
}

void configure_fsmc()
{
    gpio::enable_ahb3(0);
    *reinterpret_cast<volatile uint32_t*>(FSMC_BTR4) = 1U | (3U << 8);
    *reinterpret_cast<volatile uint32_t*>(FSMC_BCR4) = 1U | (1U << 4) | (1U << 12);
}

// 0xD3 returns a dummy word, then 0x00, then the ID2 byte (0x93 on ILI9341).
void log_panel_id()
{
    write_cmd(0xD3U);
    read_data();
    read_data();
    uint16_t const id2 = static_cast<uint16_t>(read_data() & 0xFFU);
    TextBuffer text;
    text.text("lcd id2=");
    text.hex(id2);
    text.text(" (ILI9341 expects 0x93)\r\n");
    uart_send(text.data(), text.size());
}
}

void display_init()
{
    gpio::enable_ahb1(3);
    gpio::enable_ahb1(4);
    gpio::enable_ahb1(5);
    gpio::enable_ahb1(6);
    configure_fsmc_pins();
    reset_lcd();
    configure_fsmc();
    log_panel_id();

    command(0x01U, {});
    board_delay_ms(120);
    command(0xCFU, {0x00, 0x83, 0x30});
    command(0xEDU, {0x64, 0x03, 0x12, 0x81});
    command(0xE8U, {0x85, 0x01, 0x79});
    command(0xCBU, {0x39, 0x2C, 0x00, 0x34, 0x02});
    command(0xF7U, {0x20});
    command(0xEAU, {0x00, 0x00});
    command(0xC0U, {0x26});
    command(0xC1U, {0x11});
    command(0xC5U, {0x35, 0x3E});
    command(0xC7U, {0xBE});
    command(0x36U, {0x08});
    command(0x3AU, {0x55});
    command(0xB1U, {0x00, 0x1B});
    command(0xB6U, {0x0A, 0xA2});
    command(0xF2U, {0x00});
    command(0x26U, {0x01});
    command(0xE0U, {0x0F, 0x31, 0x2B, 0x0C, 0x0E, 0x08, 0x4E, 0xF1,
                    0x37, 0x07, 0x10, 0x03, 0x0E, 0x09, 0x00});
    command(0xE1U, {0x00, 0x0E, 0x14, 0x03, 0x11, 0x07, 0x31, 0xC1,
                    0x48, 0x08, 0x0F, 0x0C, 0x31, 0x36, 0x0F});
    command(0x11U, {});
    board_delay_ms(120);
    command(0x29U, {});
    gpio::write(LCD_BACKLIGHT.port, LCD_BACKLIGHT.pin, true);
}

void display_draw_frame(InteractionState const& state)
{
    fill_rect(0, 0, WIDTH, HEIGHT, BLACK);
    draw_number(36, 20, state.period_ms, 4, GREEN);

    draw_button(10, 100, GREEN, state.event == InteractionEvent::Faster, "FASTER", BLACK);
    draw_button(125, 100, RED, state.event == InteractionEvent::Slower, "SLOWER", WHITE);
    draw_button(10, 155, BLUE, state.event == InteractionEvent::Mode, "MODE", WHITE);
    draw_button(125, 155, YELLOW, state.event == InteractionEvent::Message, "MESSAGE", BLACK);

    draw_number(36, 225, state.event_number, 4, WHITE);
    fill_rect(10, 300, 220, 10, state.alternating ? BLUE : GREEN);
}

void display_draw_target(unsigned index, TouchPoint point)
{
    constexpr char const* hints[] = {"TAP TOP LEFT", "TAP TOP RIGHT", "TAP BOTTOM LEFT"};
    fill_rect(0, 0, WIDTH, HEIGHT, BLACK);
    draw_number(36, 20, index + 1U, 1, WHITE);
    draw_text(20, 140, "CALIBRATE", WHITE);
    draw_text(20, 160, hints[index], WHITE);
    fill_rect(static_cast<uint16_t>(point.x - 6), static_cast<uint16_t>(point.y - 6), 12, 12, WHITE);
}
