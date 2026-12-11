#pragma once

#include <iostream>

inline int failures = 0;

#define CHECK(...) \
    do { \
        if (!(__VA_ARGS__)) { \
            ++failures; \
            std::cerr << __FILE__ << ':' << __LINE__ << ": " << #__VA_ARGS__ << '\n'; \
        } \
    } while (false)
