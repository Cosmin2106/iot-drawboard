#pragma once

#include <cstdint>
#include <string>
#include <tuple>

#define PUZZLE_OWNER "Cosmin"

inline bool puzzle_input_open = false;
inline bool puzzle_input_both_pots = true;
inline int image_answer = 0;
inline uint32_t last_image_id = 0;
extern std::tuple<char, char, std::string> puzzle_mac_res;

typedef struct {
    const char* initial;
    const char* button;
    const char* succeeded;
    const char* failed;
    bool (*verify)(int);
} puzzle_step_t;

void gen_puzzle_mac();

bool secret_step0(int);

bool verify_step1(int);

bool verify_step2(int);

bool verify_step3(int);

bool verify_step4(int);

bool verify_step5(int);

bool verify_step6(int);
