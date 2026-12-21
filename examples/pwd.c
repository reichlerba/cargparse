#include <stdio.h>
#include <unistd.h>
#include <stdlib.h>
#include <linux/limits.h>
#include "../cargparse.h"

void help() {
    printf("Help called!\n");
    exit(0);
}

bool use_logical_behavior(int argc, char* argv[]) {
    ArgParser* parser = ArgParserCreate();
    
    FlagArgId help_id = addFlagArg(parser, NULL, "--help", CRG_OVERRIDE);

    FlagArgId behavior_ids[2];
    addMutexFlags( // Users should only pass one flag in this group xor the other.
        parser, 
        false, // Neither flag in this group is required.
        0, // cargparse flags -> Not needed: -L and -P don't take extra arguments.
        behavior_ids, // Array to populate with an id for each flag.
        2, // Number of mutex flags == len(behavior_ids).
        "-L", NULL, // First flag has name_short "-L" and no long name.
        "-P", NULL // Second flag has name_short "-P" and no long name.
    );

    Args* args = parseArgs(parser, argc, argv);
    ArgParserDestroy(parser);

    bool use_logical_behavior = true; // Default behavior.
    if(hasFlag(args, behavior_ids[1])) {
        // User passed in "-P"
        use_logical_behavior = false;
    } // else: User either passed in "-L" or passed in nothing.
    if(hasFlag(args, help_id))
        help();
    ArgsDestroy(args);


    return use_logical_behavior;
}

int pwd_logical() {
    const char *logical_pwd = getenv("PWD");
    if (logical_pwd != NULL && logical_pwd[0] == '/') {
        printf("%s\n", logical_pwd);
        return 0;
    }
    return 1;
}
int pwd_physical() {
    char cwd[PATH_MAX];
    if (getcwd(cwd, sizeof(cwd)) != NULL) {
        printf("%s\n", cwd);
        return 0;
    }
    return 1;
}

int main(int argc, char* argv[]) {
    if(use_logical_behavior(argc, argv)) {
        printf("Logging: Executing pwd_logical()...\n");
        return pwd_logical();
    } else {
        printf("Logging: Executing pwd_physical()...\n");
        return pwd_physical();
    }
}
