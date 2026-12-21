#include <stdio.h>
#include "../cargparse.h"

enum Flags {
    A = 1 << 0,
    b = 1 << 1,
    e = 1 << 2,
    E = 1 << 3,
    n = 1 << 4,
    s = 1 << 5,
    t = 1 << 6,
    T = 1 << 7,
    v = 1 << 8,
    HELP = 1 << 9,
    VERSION = 1 << 10,
};

#define NUM_FLAGS 11

void parse_flags(bool flags[], int argc, char* argv[]) {
    ArgParser* parser = ArgParserCreate();

    add0PlusPositionalArgs(parser, "file");

    FlagArgId flag_ids[NUM_FLAGS];

    flag_ids[0] = addFlagArg(parser, "-A", "--show-all", 0);
    flag_ids[1] = addFlagArg(parser, "-b", "--number-nonblank", 0);
    flag_ids[2] = addFlagArg(parser, "-e", NULL, 0);
    flag_ids[3] = addFlagArg(parser, "-E", "--show-ends", 0);
    flag_ids[4] = addFlagArg(parser, "-n", "--number", 0);
    flag_ids[5] = addFlagArg(parser, "-s", "--squeeze-blank", 0);
    flag_ids[6] = addFlagArg(parser, "-t", NULL, 0);
    flag_ids[7] = addFlagArg(parser, "-T", "--show-tabs", 0);
    (void)addFlagArg(parser, "-u", NULL, 0); // ignored
    flag_ids[8] = addFlagArg(parser, "-v", "--show_nonprinting", 0);

    flag_ids[9] = addFlagArg(parser, NULL, "--help", CRG_OVERRIDE);
    flag_ids[10] = addFlagArg(parser, NULL, "--version", CRG_OVERRIDE);

    Args* args = parseArgs(parser, argc, argv);
    ArgParserDestroy(parser);

    for(uint8_t i = 0; i < NUM_FLAGS; i++) {
        flags[i] = hasFlag(args, flag_ids[i]);
    }
    ArgsDestroy(args);

}

int main(int argc, char* argv[]) {
    bool flags[NUM_FLAGS];
    parse_flags(flags, argc, argv);

    if(flags[9]) {
        // --help
        printf("Printing help information...\n");
        //...

    } else if(flags[10]) {
        // --version
        printf("Printing version information...\n");
        //...
    } else {
        // process flags ...
        printf("Processing flags...\n");
        //...
    }
    return 0;
}
