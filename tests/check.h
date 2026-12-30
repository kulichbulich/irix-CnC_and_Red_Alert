// The few things a test needs. A test is a program that returns 0 on success.
#pragma once

#include <stdio.h>

static int Failures = 0;

#define CHECK(condition) \
    do { \
        if(!(condition)) { \
            printf("%s:%d: %s\n", __FILE__, __LINE__, #condition); \
            Failures++; \
        } \
    } while(0)

#define CHECK_EQUAL(value, expected) \
    do { \
        long long value_ = (long long)(value), expected_ = (long long)(expected); \
        if(value_ != expected_) { \
            printf("%s:%d: %s is %lld, expected %lld\n", __FILE__, __LINE__, #value, value_, expected_); \
            Failures++; \
        } \
    } while(0)

static inline int Test_Result()
{
    if(Failures)
        printf("%d failed\n", Failures);
    return Failures != 0;
}
