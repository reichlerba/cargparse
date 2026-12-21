// (C) Benjamin Reichler, December 2026

#include "cargparse.h"

#include <stdarg.h>
#include <assert.h>
#include <stdlib.h>
#include <string.h>
#include <stdio.h>

typedef uint32_t FlagGroupId;

typedef struct FlagArgNode {
    bool required;
    uint16_t flags;
    FlagGroupId group_id; // for mutexes
    char* name_short; // pointer into .rodata
    char* name_long; // pointer into .rodata
    struct FlagArgNode* next;
} FlagArgNode;

typedef struct PositionalArgNode {
    struct PositionalArgNode* next; // NULL if this is last PositionalArgNode
} PositionalArgNode;

struct ArgParser { // ArgParser is responsible for deallocating each of its members
    FlagArgNode* flag_args; // Each call to addFlagArg() adds a new node to linked list (starts NULL)
    PositionalArgNode* required_positional_args; // linked list of PositionalArgNode objects from first declared to last declared
    PositionalArgNode* last_required_positional_arg_before_optionals; // if(include_optional_positional_args){If optional positional args come first, NULL; else points to last specified required positional args}else{NULL}
    bool include_optional_positional_args; // true iff add0PlusPositionalArgs() has been called
};

typedef struct ParsedFlagNode {
    FlagArgId id;
    char** extra_args; // returned by getFlagExtraArgs() (array of strings), (of len 0 if no CRG_PLUS?ARG)
    struct ParsedFlagNode* next;
} ParsedFlagNode;

struct Args { 
    char* executable_name;
    // Args is responsible for deallocating every ParsedFlagNode
    ParsedFlagNode* flag_args;
    // Pointers into argv (no need to deallocate strings, on stack)
    char** required_positional_args;
    char** optional_positional_args; // returned on getAllOptPositionalArgs(), NULL if no add0PlusPositionalArgs()
    size_t count_optional_positionals;
};

ArgParser* ArgParserCreate() {
    ArgParser* parser = malloc(sizeof(*parser));
    if(parser != NULL) {
        // Initialize
        *parser = (ArgParser){
            .flag_args = NULL,
            .required_positional_args = NULL,
            .last_required_positional_arg_before_optionals = NULL,
            .include_optional_positional_args = false,
        };
    }

    return parser;
}

void ArgParserDestroy(ArgParser* parser) {
    if(parser == NULL) {
        return;
    }

    {
        // Deallocate each FlagArgNode
        FlagArgNode* node = parser->flag_args;
        while(node != NULL) {
            // Need to deallocate node
            FlagArgNode* next_node = node->next;
            // If any data inside FlagArgNode is allocated on heap, free now.
            // node->name_* is not owned (reference / in .rodata if string literal)

            free(node);
            node = next_node;
        }
    }

    {
        // Deallocate each PositionalArgNode
        PositionalArgNode* node = parser->required_positional_args;
        while(node != NULL) {
            // Need to deallocate node
            PositionalArgNode* next_node = node->next;
            // If any data inside PositionalArgNode is allocated on heap, free now.

            free(node);
            node = next_node;
        }

        // Note that last_required_positional_arg_before_optionals is either
        // NULL, or points into one of these nodes that have been freed.
    }

    free(parser);
}

void ArgsDestroy(Args* args) {
    if(args == NULL) {
        return;
    }

    {
        // Free each ParsedFlagNode
        ParsedFlagNode* node = args->flag_args;
        while(node != NULL) {
            // Deallocate node
            ParsedFlagNode* next_node = node->next;
            char** extra_args = node->extra_args;
            // Each string in extra_args is in argv (reference, not owned).
            // The array extra_args itself is owned and on heap.
            free(extra_args);

            free(node);
            node = next_node;
        }
    }

    {
        // Free arrays of strings
        free(args->required_positional_args);
        if(args->optional_positional_args != NULL)
            free(args->optional_positional_args);
        // Note that each array holds strings on the stack (in argv).
    }

    free(args);
}

// For internal cargparse.c use (tuple).
typedef struct NotatedPosArgNode {
    PositionalArgNode* node;
    PosArgId id;
} NotatedPosArgNode;
typedef struct NotatedFlagArgNode {
    FlagArgNode* node;
    FlagArgId id;
} NotatedFlagArgNode;

// Given non-null pointer (reference), find end of linked-list (last->next == NULL).
// .node is last node and .id is how many traversals were taken (0-indexed identifier of .node).
// For internal cargparse.c use.
NotatedPosArgNode getLastPositionalArgNode(PositionalArgNode node[static 1]) {
    assert(node != NULL && "Can only get last PositionalArgNode* from a non-null pointer.");

    PosArgId id = 0;

    while(node->next != NULL) {
        id++;
        node = node->next;
    }

    NotatedPosArgNode node_and_id = { .node = node, .id = id };

    return node_and_id;
}
// Given non-null pointer (reference), find end of linked-list (last->next == NULL).
// .node is last node and .id is how many traversals were taken (0-indexed identifier of .node).
// For internal cargparse.c use.
NotatedFlagArgNode getLastFlagArgNode(FlagArgNode node[static 1]) {
    assert(node != NULL && "Can only get last FlagArgNode* from a non-null pointer.");

    FlagArgId id = 0;

    while(node->next != NULL) {
        id++;
        node = node->next;
    }

    NotatedFlagArgNode node_and_id = { .node = node, .id = id };

    return node_and_id;
}
ParsedFlagNode* getLastParsedFlagNode(ParsedFlagNode node[static 1]) {
    assert(node != NULL && "Can only get last FlagArgNode* from a non-null pointer.");

    while(node->next != NULL) {
        node = node->next;
    }

    return node;
}

PosArgId addReqPositionalArg(ArgParser* parser, char* arg_name) {
    assert(parser != NULL && "parser must be a pointer to a valid ArgParser");

    PositionalArgNode* new_positional_arg = malloc(sizeof(*new_positional_arg));
    assert(new_positional_arg != NULL && "malloc() could not allocate room for a PositionalArgNode");
    *new_positional_arg = (PositionalArgNode){
        .next = NULL,
    };

    PositionalArgNode* first_node = parser->required_positional_args;
    PosArgId id = 0;
    if(first_node == NULL) {
        parser->required_positional_args = new_positional_arg;
    } else {
        NotatedPosArgNode last_node = getLastPositionalArgNode(first_node);
        last_node.node->next = new_positional_arg;
        id = last_node.id + 1;
    }
    return id;
}

void add0PlusPositionalArgs(ArgParser* parser, char* group_name) {
    assert(parser != NULL && "parser must be a pointer to a valid ArgParser");

    assert(!parser->include_optional_positional_args 
        && "add0PlusPositionalArgs() may be called only once per parser.");
    parser->include_optional_positional_args = true;

    if(parser->required_positional_args != NULL) {
        parser->last_required_positional_arg_before_optionals = 
            getLastPositionalArgNode(parser->required_positional_args).node;
    } // else stays NULL
}

void addMutexFlags(ArgParser* parser, bool required, uint16_t flags, FlagArgId flag_ids[], size_t count_flags, ...) {
    assert(parser != NULL && "parser must be a pointer to a valid ArgParser");

    FlagGroupId group_id = 0;
    if(parser->flag_args != NULL) {
        group_id = getLastFlagArgNode(parser->flag_args).node->group_id + 1;
    }

    va_list function_args;
    va_start(function_args, count_flags);
    for(size_t i = 0; i < count_flags; i++) {

        char* flag_name_short = va_arg(function_args, char*);
        char* flag_name_long = va_arg(function_args, char*);

        assert((flag_name_short != NULL || flag_name_long != NULL) && "Flag args must have some name.");

        FlagArgNode* node = malloc(sizeof(*node));
        assert(node != NULL && "malloc() could not allocate room for a FlagArgNode");
        *node = (FlagArgNode){ 
            .required = required, 
            .flags = flags, 
            .group_id = group_id,
            .name_short = flag_name_short, 
            .name_long = flag_name_long,
            .next = NULL,
        };

        if(parser->flag_args == NULL) {
            parser->flag_args = node;
            flag_ids[i] = 0;
        } else {
            NotatedFlagArgNode last_node = getLastFlagArgNode(parser->flag_args);
            last_node.node->next = node;
            flag_ids[i] = last_node.id + 1;
        }

        
    }
    va_end(function_args);
}

FlagArgId addFlagArg(ArgParser* parser, char* name_short, char* name_long, uint16_t flags) {
    FlagArgId flag_ids[1];
    addMutexFlags(parser, false, flags, flag_ids, 1, name_short, name_long);
    return flag_ids[0];
}

// Returns -1 if arg is not a flag in flag_args `node`,
// else the the index of the matching flag.
// For internal use in cargparse.c.
long long argInFlagArgs(const char arg[static 1], const FlagArgNode* node) {
    long long index = 0;
    while(node != NULL) {
        bool matches_short = false, matches_long = false;
        if(node->name_short != NULL) {
            matches_short = strcmp(node->name_short, arg) == 0;
        }
        if(node->name_long != NULL) {
            matches_long = strcmp(node->name_long, arg) == 0;
        }
        if(matches_short || matches_long) {
            // Found
            return index;
        }
        node = node->next;
        index++;
    }
    return -1;
}

void error(char* flag, uint16_t expected_extra_args, unsigned int received_extra_args) {
    printf(
        "USAGE ERROR: Expected %u arguments after %s, but received %u.\n", 
        (unsigned)expected_extra_args, flag, received_extra_args
    );
    exit(1);
}

uint16_t getNumExtraArgsAfterFlag(uint16_t flags) { // FlagArgNode.flags
    return ((flags & CRG_PLUS1ARG) ? 1 : 0) + ((flags & CRG_PLUS2ARG) ? 2 : 0);
}

char** getExtraArgsForParsedFlagNode(ArgParser parser[static 1], size_t index_into_parser_flag_args, int argc, char* argv[], int index_into_argv) {
    FlagArgNode* flag = parser->flag_args;
    assert(flag != NULL && "parser must have flag_args to get extra args for it.");
    for(size_t i = 0; i < index_into_parser_flag_args; i++) {
        flag = flag->next;
        assert(flag != NULL && "parser must have flag_args to get extra args for it.");
    }
    uint16_t num_extra_args = getNumExtraArgsAfterFlag(flag->flags);

    char** extra_args = calloc(num_extra_args, sizeof(*extra_args));
    assert((num_extra_args == 0 || extra_args != NULL) && "calloc() could not allocate room for enough strings.");

    for(int i = 0; i < num_extra_args; i++) {
        if(i + index_into_argv + 1 >= argc) {
            // Client did not pass enough args in on command line
            // Flag argv[index_into_argv] expected num_extra_args, received i
            error(argv[index_into_argv], num_extra_args, i);
        }
        extra_args[i] = argv[i + index_into_argv + 1];
    }

    return extra_args;
}

FlagArgNode* getFlagArgNodeNumber(FlagArgNode flag_args[static 1], size_t index) {
    for(size_t i = 0; i < index; i++) {
        flag_args = flag_args->next;
        assert(flag_args != NULL && "Not enough FlagArgNodes to reach this index.");
    }
    return flag_args;
}

Args* parseArgs(ArgParser* parser, int argc, char* argv[]) {
    // assert(parser != NULL && "parser must be a pointer to a valid ArgParser.");
    // assert(argv != NULL && "argv must be command line arguments, not NULL.");
    // assert(argc > 0 && "Could not find any command line arguments.");

    // ParsedFlagNode* args_flag_args = NULL;
    // char** optional_positional_args = NULL;

    // // Parse each element in argv.
    // for(int i = 1; i < argc; i++) {
    //     char* arg = argv[i];

    //     {
    //         // Check if arg is a flag
    //         long long index = argInFlagArgs(arg, parser->flag_args);
    //         if(index >= 0) {
    //             // arg is a matching flag
    //             ParsedFlagNode* flag_node = malloc(sizeof(*flag_node));
    //             assert(flag_node != NULL && "malloc() could not allocate room for a ParsedFlagNode");
    //             *flag_node = (ParsedFlagNode){
    //                 .id = index,
    //                 .extra_args = getExtraArgsForParsedFlagNode(parser, index, argc, argv, i),
    //                 .next = NULL,
    //             };
    //             // Put into args_flag_args
    //             if(args_flag_args == NULL) {
    //                 args_flag_args = flag_node;
    //             } else {
    //                 getLastParsedFlagNode(args_flag_args)->next = flag_node;
    //             }
    //             // If flag_node has any CRG_PLUS?ARG, .extra_args consumed them
    //             FlagArgNode* matching_flag = getFlagArgNodeNumber(parser->flag_args, index);
    //             i += getNumExtraArgsAfterFlag(matching_flag->flags);
    //             // Go to next iteration
    //             continue;
    //         }
    //     }

    //     {
    //         // If last_required_positional_arg_before_optionals == NULL, parse remaining required back to front, then parse all optionals.

    //         // else check if required positional

    //         // If required positional matches last_required_positional_arg_before_optionals, parse remaining required back to front, then parse all optionals.
    //     }

    // }

    // // return args
    // Args* heap_args = malloc(sizeof(*heap_args));
    // assert(heap_args != NULL && "malloc() could not allocate room for an Args");
    // *heap_args = (Args){
    //     .executable_name = argv[0],
    //     .flag_args = args_flag_args,
    //     .required_positional_args = ,
    //     .optional_positional_args = optional_positional_args,
    //     .count_optional_positionals = ,
    // };
    // return heap_args;
    assert(parser != NULL && "parser must be a pointer to a valid ArgParser.");
    assert(argv != NULL && "argv must be command line arguments, not NULL.");
    assert(argc > 0 && "Could not find any command line arguments.");

    // Maximum possible number of positional arguments is argc - 1.
    char** positional_args = malloc((size_t)(argc - 1) * sizeof(*positional_args));
    assert(argc == 1 || positional_args != NULL);

    size_t count_positional_args = 0;
    ParsedFlagNode* args_flag_args = NULL;

    // -------------------------------------------------------------------------
    // PASS 1: Identify flags and collect positional arguments.
    // -------------------------------------------------------------------------

    for(int i = 1; i < argc; i++) {
        char* arg = argv[i];

        // Check whether this argument matches a registered flag.
        long long index = argInFlagArgs(arg, parser->flag_args);

        if(index >= 0) {
            // This is a registered flag.
            FlagArgNode* matching_flag =
                getFlagArgNodeNumber(parser->flag_args, (size_t)index);

            uint16_t num_extra_args =
                getNumExtraArgsAfterFlag(matching_flag->flags);

            // Allocate and initialize parsed flag node.
            ParsedFlagNode* flag_node = malloc(sizeof(*flag_node));
            assert(flag_node != NULL &&
                "malloc() could not allocate room for a ParsedFlagNode");

            *flag_node = (ParsedFlagNode){
                .id = (FlagArgId)index,
                .extra_args = getExtraArgsForParsedFlagNode(
                    parser, (size_t)index, argc, argv, i
                ),
                .next = NULL
            };

            // Append to parsed flags linked list.
            if(args_flag_args == NULL) {
                args_flag_args = flag_node;
            } else {
                getLastParsedFlagNode(args_flag_args)->next = flag_node;
            }

            // Skip the extra arguments consumed by this flag.
            i += num_extra_args;

            continue;
        }

        // Not a registered flag: treat as positional.
        positional_args[count_positional_args++] = arg;
    }

    // -------------------------------------------------------------------------
    // PASS 2: Validate and distribute positional arguments.
    // -------------------------------------------------------------------------

    // Count required positional arguments.
    size_t count_required_positional_args = 0;

    for(PositionalArgNode* node = parser->required_positional_args;
        node != NULL;
        node = node->next) {

        count_required_positional_args++;
    }

    // Determine how many required positionals precede the optional group.
    size_t count_required_before_optionals = 0;

    if(parser->include_optional_positional_args &&
       parser->last_required_positional_arg_before_optionals != NULL) {

        PositionalArgNode* node = parser->required_positional_args;

        while(node != NULL) {
            count_required_before_optionals++;

            if(node == parser->last_required_positional_arg_before_optionals) {
                break;
            }

            node = node->next;
        }

        assert(node != NULL &&
            "last_required_positional_arg_before_optionals must belong to required_positional_args");
    }

    // Validate the number of required positional arguments.
    if(count_positional_args < count_required_positional_args) {
        fprintf(stderr,
            "USAGE ERROR: Expected at least %zu positional arguments, but received %zu.\n",
            count_required_positional_args,
            count_positional_args
        );

        fprintf(stderr, "Usage: %s [arguments...]\n", argv[0]);

        exit(1);
    }

    // Determine the number of optional positional arguments.
    size_t count_optional_positionals = 0;

    if(parser->include_optional_positional_args) {
        count_optional_positionals =
            count_positional_args - count_required_positional_args;
    } else {
        // Without optional positional arguments, every positional is required.
        if(count_positional_args != count_required_positional_args) {
            fprintf(stderr,
                "USAGE ERROR: Expected exactly %zu positional arguments, but received %zu.\n",
                count_required_positional_args,
                count_positional_args
            );

            fprintf(stderr, "Usage: %s [arguments...]\n", argv[0]);

            exit(1);
        }
    }

    // Allocate required positional argument array.
    char** required_positional_args = NULL;

    if(count_required_positional_args > 0) {
        required_positional_args = malloc(
            count_required_positional_args * sizeof(*required_positional_args)
        );

        assert(required_positional_args != NULL &&
            "malloc() could not allocate required positional argument array");
    }

    // Allocate optional positional argument array if configured.
    char** optional_positional_args = NULL;

    if(parser->include_optional_positional_args) {
        // Allocate at least one element so NULL means optionals weren't configured.
        size_t allocation_count = count_optional_positionals > 0
            ? count_optional_positionals
            : 1;

        optional_positional_args = malloc(
            allocation_count * sizeof(*optional_positional_args)
        );

        assert(optional_positional_args != NULL &&
            "malloc() could not allocate optional positional argument array");
    }

    // First, populate required positionals declared before optionals.
    for(size_t i = 0; i < count_required_before_optionals; i++) {
        required_positional_args[i] = positional_args[i];
    }

    // Then, populate optional positionals.
    for(size_t i = 0; i < count_optional_positionals; i++) {
        optional_positional_args[i] =
            positional_args[count_required_before_optionals + i];
    }

    // Finally, populate required positionals declared after optionals.
    size_t count_required_after_optionals =
        count_required_positional_args - count_required_before_optionals;

    for(size_t i = 0; i < count_required_after_optionals; i++) {
        required_positional_args[count_required_before_optionals + i] =
            positional_args[
                count_positional_args - count_required_after_optionals + i
            ];
    }

    // Temporary positional pointer array is no longer needed.
    free(positional_args);

    // -------------------------------------------------------------------------
    // PASS 3: Validate mutex flag groups.
    // -------------------------------------------------------------------------

    for(FlagArgNode* flag = parser->flag_args;
        flag != NULL;
        flag = flag->next) {

        // Only validate each group once.
        bool already_checked = false;

        for(FlagArgNode* previous = parser->flag_args;
            previous != flag;
            previous = previous->next) {

            if(previous->group_id == flag->group_id) {
                already_checked = true;
                break;
            }
        }

        if(already_checked) {
            continue;
        }

        size_t count_group_flags_passed = 0;

        for(ParsedFlagNode* parsed = args_flag_args;
            parsed != NULL;
            parsed = parsed->next) {

            FlagArgNode* parsed_definition =
                getFlagArgNodeNumber(parser->flag_args, parsed->id);

            if(parsed_definition->group_id == flag->group_id) {
                count_group_flags_passed++;
            }
        }

        if(count_group_flags_passed > 1 ||
           (flag->required && count_group_flags_passed != 1)) {

            fprintf(stderr, "USAGE ERROR: ");

            if(flag->required) {
                fprintf(stderr, "Exactly one flag from this group must be passed.\n");
            } else {
                fprintf(stderr, "No more than one flag from this group may be passed.\n");
            }

            fprintf(stderr, "Usage: %s [arguments...]\n", argv[0]);

            exit(1);
        }
    }

    // -------------------------------------------------------------------------
    // Construct and return Args.
    // -------------------------------------------------------------------------

    Args* heap_args = malloc(sizeof(*heap_args));

    assert(heap_args != NULL && "malloc() could not allocate room for an Args");

    *heap_args = (Args){
        .executable_name = argv[0],
        .flag_args = args_flag_args,
        .required_positional_args = required_positional_args,
        .optional_positional_args = optional_positional_args,
        .count_optional_positionals = count_optional_positionals
    };

    return heap_args;
}


char* getPositionalArg(Args* args, PosArgId id) {
    return args->required_positional_args[id];
}

size_t countOptPositionalArgs(Args* args) {
    return args->count_optional_positionals;
}

char** getAllOptPositionalArgs(Args* args) {
    return args->optional_positional_args;
}

bool hasFlag(Args* args, FlagArgId id) {
    ParsedFlagNode* node = args->flag_args;
    while(node != NULL) {
        if(node->id == id) {
            return true;
        }
        node = node->next;
    }
    return false;
}

char** getFlagExtraArgs(Args* args, FlagArgId id) {
    ParsedFlagNode* node = args->flag_args;
    while(node != NULL) {
        if(node->id == id) {
            return node->extra_args;
        }
        node = node->next;
    }
    return NULL;
}
