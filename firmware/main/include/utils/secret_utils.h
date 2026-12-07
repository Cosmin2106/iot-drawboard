#pragma once

#include <array>
#include <string>
#include <utility>

inline bool puzzle_input_open = false;
inline bool puzzle_input_both_pots = true;
inline std::tuple<char, char, std::string> puzzle_mac_res{};

typedef struct {
    const char* initial;
    const char* button;
    const char* succeeded;
    const char* failed;
    bool (*verify)();
} puzzle_step_t;

void gen_puzzle_mac();

bool secret_step0();

bool verify_step1();

bool verify_step2();

static constexpr std::array StepWithInputs{
    std::pair{1, true},
    std::pair{2, true}
};

static constexpr std::array PuzzleSteps{
    puzzle_step_t{
        .initial = "",
        .button = "???",
        .succeeded = "Now we're talking. Refresh the page for your next step.",
        .failed =
        "Hey there. I know you, but you don't know me yet. Show me that you care about this thing, then come back. But first, let's lay down some ground rules:\n\n"
        "- The only other device you need is your phone to load this web UI;\n"
        "- Do not disassemble, reflash, or modify the console hardware;\n"
        "- Do not use generative AI;\n"
        "- The end of this puzzle will be obvious;\n"
        "- If you need hints, you know how to ask.\n\n"
        "Keep in mind: if I find out you used generative AI, I WILL brick myself forever.",
        .verify = secret_step0
    },
    puzzle_step_t{
        .initial =
        "Time to warm up. Use my UI to input the missing numbers. Press\"Verify\" when you're ready.\n\n"
        "(1, 100)\n"
        "(3, 93)\n"
        "(9, 79)\n"
        "(_, _)",
        .button = "Start",
        .succeeded = "Ready for some more? Reload the page to continue.",
        .failed = "Not quite. Try again.",
        .verify = verify_step1
    },
    puzzle_step_t{
        .initial = "MAC",
        .button = "Start",
        .succeeded = "Good catch! Reload the page to continue.",
        .failed = "That's not it, try again.",
        .verify = verify_step2
    }
};
