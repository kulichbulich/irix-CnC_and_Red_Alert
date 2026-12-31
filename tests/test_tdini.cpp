// The INI files of Tiberian Dawn (TD/profile.cpp) with the line ends of DOS and Unix.
#include <ctype.h>
#include <string.h>

#include "check.h"

int WWGetPrivateProfileInt(char const *section, char const *entry, int def, char *profile);
char *WWGetPrivateProfileString(char const *section, char const *entry, char const *def, char *retbuffer, int retlen, char *profile);
bool WWWritePrivateProfileString(char const *section, char const *entry, char const *string, char *profile);

static char Profile[4096];

// '|' stands for the end of a line. The bytes after the text are no zeros, as after an earlier longer text; the
// zeros behind them keep a function that reads on there from leaving the buffer.
static void Set(const char *text, const char *newline)
{
    char *out = Profile;
    memset(Profile, 0, sizeof(Profile));
    memset(Profile, 'Z', sizeof(Profile) / 4);
    for(; *text; text++) {
        if(*text == '|') {
            strcpy(out, newline);
            out += strlen(newline);
        } else
            *out++ = *text;
    }
    *out = 0;
}

static bool Has(const char *section, const char *entry, const char *expected)
{
    char value[32];
    WWGetPrivateProfileString(section, entry, "default", value, sizeof(value), Profile);
    if(strcmp(value, expected))
        printf("[%s] %s is \"%s\", expected \"%s\"\n", section, entry, value, expected);
    return !strcmp(value, expected);
}

static void Test_Read(const char *newline)
{
    Set("[Intro]|PlayIntro=No||[Empty]||[MultiPlayer]|Handle = Two Words |Socket=|Color=2|Side=1", newline);
    CHECK(Has("Intro", "PlayIntro", "No"));
    CHECK(Has("MultiPlayer", "Handle", "Two Words"));
    CHECK(Has("MultiPlayer", "Socket", "default"));
    CHECK(Has("MultiPlayer", "PlayIntro", "default")); // of another section
    CHECK(Has("Empty", "Handle", "default"));
    CHECK(Has("Missing", "Handle", "default"));
    CHECK_EQUAL(WWGetPrivateProfileInt("MultiPlayer", "Color", 7, Profile), 2);
    CHECK_EQUAL(WWGetPrivateProfileInt("MultiPlayer", "Side", 7, Profile), 1); // the last line has no end
    CHECK_EQUAL(WWGetPrivateProfileInt("MultiPlayer", "Phone", 7, Profile), 7);

    // no value at the end of the file
    Set("[MultiPlayer]|Side=", newline);
    CHECK_EQUAL(WWGetPrivateProfileInt("MultiPlayer", "Side", 7, Profile), 7);

    // the names of all entries, each with a zero
    char names[64];
    Set("[A]|One=1|Two=2||[B]|Three=3|", newline);
    memset(names, 0, sizeof(names));
    WWGetPrivateProfileString("A", NULL, NULL, names, sizeof(names), Profile);
    CHECK(memcmp(names, "One\0Two\0", 9) == 0);
}

static void Test_Write(const char *newline)
{
    Set("[Intro]|PlayIntro=No||[Empty]||[MultiPlayer]|Handle=O2|Side=1", newline);
    WWWritePrivateProfileString("MultiPlayer", "Side", "0", Profile); // the last line
    WWWritePrivateProfileString("MultiPlayer", "Handle", "R10K", Profile);
    WWWritePrivateProfileString("Intro", "PlayIntro", "Yes", Profile);
    WWWritePrivateProfileString("Empty", "New", "3", Profile);
    WWWritePrivateProfileString("Added", "Entry", "4", Profile);
    CHECK(Has("MultiPlayer", "Side", "0"));
    CHECK(Has("MultiPlayer", "Handle", "R10K"));
    CHECK(Has("Intro", "PlayIntro", "Yes"));
    CHECK(Has("Empty", "New", "3"));
    CHECK(Has("Added", "Entry", "4"));
    // replaced, not added a second time, and nothing from behind the text
    const char *side = strstr(Profile, "Side=");
    CHECK(side && !strstr(side + 1, "Side="));
    CHECK(!strstr(Profile, "O2") && !strchr(Profile, 'Z'));
}

int main(int argc, char **argv)
{
    Test_Read("\r\n");
    Test_Read("\n");
    Test_Write("\r\n");
    Test_Write("\n");
    return Test_Result();
}
