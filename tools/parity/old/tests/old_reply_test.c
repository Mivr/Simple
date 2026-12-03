#include <string.h>

#include "ctest/ctest.h"
#include "tools/parity/old/parity_old.h"

enum { ARENA_BYTES = 1048576, TEXT_BYTES = 4096 };

static _Alignas(16) unsigned char arena_room[ARENA_BYTES];
static char text_room[TEXT_BYTES];
static core_buf_t text;

static bool read_reply(const char *response, bool tool_call) {
    core_arena_t arena;
    if (!core_arena_init(&arena, arena_room, sizeof arena_room) || !core_buf_init(&text, text_room, sizeof text_room)) {
        return false;
    }
    return parity_old_reply(core_str_from_cstr(response), tool_call, &arena, &text);
}

static void t_a_tool_result_gives_its_text_and_flag(ctest_t *test) {
    CHECK(test, !read_reply("HTTP/1.1 200 OK\r\nContent-Length: 9\r\n\r\n{\"jsonrpc\":\"2.0\",\"id\":1,\"result\":{\"content\":"
                            "[{\"type\":\"text\",\"text\":\"A\\nb\"}],\"isError\":false}}",
                            true));
    CHECK_EQ_STR(test, core_buf_cstr(&text), "A\nb");
    CHECK(test, read_reply("HTTP/1.1 200 OK\r\n\r\n{\"result\":{\"content\":[{\"type\":\"text\",\"text\":\"No.\"}],"
                           "\"isError\":true}}",
                           true));
    CHECK_EQ_STR(test, core_buf_cstr(&text), "No.");
    CHECK(test, !read_reply("HTTP/1.1 200 OK\r\n\r\n{\"result\":{\"content\":[{\"text\":\"plain\"}]}}", true));
    CHECK_EQ_STR(test, core_buf_cstr(&text), "plain");
}

static void t_an_error_answer_gives_its_status_and_body(ctest_t *test) {
    CHECK(test, read_reply("HTTP/1.1 403 Forbidden\r\nContent-Length: 0\r\n\r\n", true));
    CHECK_EQ_STR(test, core_buf_cstr(&text), "http 403");
    CHECK(test, read_reply("HTTP/1.1 200 OK\r\n\r\n{\"jsonrpc\":\"2.0\",\"id\":1,\"error\":{\"code\":-32602}}", true));
    CHECK_EQ_STR(test, core_buf_cstr(&text), "http 200 {\"jsonrpc\":\"2.0\",\"id\":1,\"error\":{\"code\":-32602}}");
    CHECK(test, read_reply("HTTP/1.1 400 Bad\r\n\r\nnot json", false));
    CHECK_EQ_STR(test, core_buf_cstr(&text), "http 400 not json");
    CHECK(test, read_reply("garbage", false));
    CHECK_EQ_STR(test, core_buf_cstr(&text), "http 0");
    CHECK(test, read_reply("HTTP/1.1 2x0 OK\r\n\r\n{}", false));
    CHECK_EQ_STR(test, core_buf_cstr(&text), "http 0 {}");
}

static void t_a_list_result_gives_the_whole_body(ctest_t *test) {
    static const char body[] = "{\"jsonrpc\":\"2.0\",\"id\":1,\"result\":{\"tools\":[]}}";
    char response[256] = "HTTP/1.1 200 OK\r\nContent-Type: application/json\r\n\r\n";
    strcat(response, body);
    CHECK(test, !read_reply(response, false));
    CHECK_EQ_STR(test, core_buf_cstr(&text), body);
    CHECK(test, read_reply(response, true));
    CHECK(test, strncmp(core_buf_cstr(&text), "http 200 {", 10) == 0);
}

CTEST_SUITE("old_reply",
            {"a_tool_result_gives_its_text_and_flag", t_a_tool_result_gives_its_text_and_flag},
            {"an_error_answer_gives_its_status_and_body", t_an_error_answer_gives_its_status_and_body},
            {"a_list_result_gives_the_whole_body", t_a_list_result_gives_the_whole_body})
