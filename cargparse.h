// (C) Benjamin Reichler, December 2026

#ifndef CARGPARSE_H
#define CARGPARSE_H

#include <stdint.h>
#include <stddef.h>
#include <stdbool.h>

/*
===============================================================================
DATA - Data types for library use.
===============================================================================
*///

// Identifier for positional argument expected by program.
typedef uint32_t PosArgId;
// Identifier for a series of 0 or more optional positional argument allowed by program.
typedef uint32_t OptPosArgsId;
// Identifier for flag argument expected by program.
typedef uint32_t FlagArgId;

// Object for parsing argc, argv.
typedef struct ArgParser ArgParser;
// Object for retrieving parsed command line arguments.
typedef struct Args Args;

// Bitwise flags for indicating what should be expected from a flag argument.
enum ArgFlags {
    CRG_PLUS1ARG = 1 << 0,
    CRG_PLUS2ARG = 1 << 1,
    CRG_OVERRIDE = 1 << 2
};


/*
===============================================================================
API - Public API for using the library.
===============================================================================
*///

/**
 * @brief Create a new `ArgParser`.
 * 
 * Use the created `ArgParser` to indicate how your program 
 * should parse command line arguments.
 * Later, destroy the `ArgParser` with `ArgParserDestroy(parser)`.
 * 
 * @return Pointer to created `ArgParser` on heap.
 */
ArgParser* ArgParserCreate();

/**
 * @brief Destroy an `ArgParser` on heap.
 * 
 * After parsing arguments, destroy an `ArgParser` created on the heap
 * with `ArgParserCreate()` in order to deallocate its memory.
 * After calling, `parser` is a dangling pointer.
 * 
 * @param parser The `ArgParser` to destroy/deallocate.
 */
void ArgParserDestroy(ArgParser* parser);

/**
 * @brief Destroy an `Args` on heap.
 * 
 * @param args The `Args` to destroy/deallocate.
 */
void ArgsDestroy(Args* args);


/**
 * @brief Indicate that `parser` should require a given positional argument.
 * 
 * After multiple calls to `addReqPositionalArg()`, `parser` will expect
 * each specified positional argument in the order specified.
 * 
 * Multiple calls to `addReqPositionalArg()` may be before and/or after 
 * a call to `add0PlusPositionalArgs()`, and `parser` will expect each 
 * required positional argument in order first, and then parse all passed
 * optional positional arguments in order. This behavior matches argument 
 * packing in Python (*args).
 * 
 * @param[in,out] parser Non-null `ArgParser` to expect the specified positional argument.
 * @param[in] arg_name Name of positional argument.
 * @return Identifier to find the specified positional argument after parsing.
 */
PosArgId addReqPositionalArg(ArgParser* parser, char* arg_name);

/**
 * @brief Indicate that `parser` should allow some extra optional positional arguments.
 * 
 * This allows a client to pass 0 or more optional positional arguments.
 * Each positional argument is filled in in order.
 * 
 * On a second call to `add0PlusPositionalArgs()`, an `assert()` will fail (abort).
 * This is because it would be ambiguous to judge where one series of optional
 * arguments ends, and where another, or a required positional argument
 * followed by more optional positional arguments, begins. This behavior 
 * matches argument packing in Python (*args).
 * 
 * @param[in,out] parser Non-null `ArgParser` to allow extra positional arguments.
 * @param[in] group_name Name of the series of optional arguments a client may pass.
 */
void add0PlusPositionalArgs(ArgParser* parser, char* group_name);

/**
 * @brief Indicate that `parser` should accept no more than one of some group of provided flags.
 * 
 * This allows the program to require that no more than one flag
 * of a specific group be passed to it; that is to say that the flags
 * in a given group are mutually exclusive. If `required`, the client
 * must pass exactly one of the flags in this group, otherwise 
 * `exit(3)` will be called during `parseArgs()`.
 * 
 * After `count_flags`, the program must pass the short name as a char* of a flag,
 * followed by the long name as a char* of the same flag, for each flag.
 * If there should only be either a short name or a long name, pass `NULL` for
 * the respective field. If both are `NULL`, an `assert()` will fail (abort).
 * 
 * @param[in,out] parser The `ArgParser` to accept one of the specified flags.
 * @param[in] required Indicates whether one of the flags in the group must be passed.
 * @param[in] flags Bitwise or'd `ArgFlags` flags for how this group should be treated.
 * @param[out] flag_ids Array of length `count_flags` to fill with respective `FlagArgId`s for each flag.
 * @param[in] count_flags Number of flags in this group.
 * @param[in] ... char* short name (starting with "-") for flag i, char* long name (starting with "--") for flag i, repeat for i in [0, count_flags).
 */
void addMutexFlags(ArgParser* parser, bool required, uint16_t flags, FlagArgId flag_ids[], size_t count_flags, ...);

/**
 * @brief Indicate that `parser` should allow a provided flag.
 * 
 * Equivalent to calling `addMutexFlags()` with the single flag provided here,
 * and as not required, and returning `flag_ids[0]`.
 * 
 * If there should only be either a short name or a long name, pass `NULL` for
 * the respective field. If both are `NULL`, an `assert()` will fail (abort).
 * 
 * @param[in,out] parser The `ArgParser` to allow the specified flag.
 * @param[in] name_short Short version to use the flag, starting with "-", else `NULL`.
 * @param[in] name_long Long (verbose) version to use the flag, starting with "--", else `NULL`.
 * @param[in] flags Bitwise or'd `ArgFlags` flags for how this group should be treated.
 * @return Identifier to find the specified flag argument after parsing.
 */
FlagArgId addFlagArg(ArgParser* parser, char* name_short, char* name_long, uint16_t flags);


/**
 * @brief Parse command line flags into an Args object.
 * 
 * @param[in] parser Rules for what to expect from `argv`.
 * @param[in] argc Number of command line arguments (length of argv), passed from `main()`.
 * @param[in] argv Command line arguments, passed from `main()`.
 * @return Pointer to the representation of the command line arguments.
 */
Args* parseArgs(ArgParser* parser, int argc, char* argv[]);


/**
 * @brief Get the text from a specified parsed positional argument.
 * 
 * @param[in] args Contains parsed command line argument information.
 * @param[in] id Specifies which command line argument to retrieve.
 * @return Parsed string of specified positional argument (pointer into argv).
 */
char* getPositionalArg(Args* args, PosArgId id);

/**
 * @brief Count how many optional positional args are contained in `args`.
 * 
 * @param[in] args Contains parsed command line argument information.
 * @return Number of optional positional arguments.
 */
size_t countOptPositionalArgs(Args* args);

/**
 * @brief Get all optional positional args passed.
 * 
 * @param[in] args Contains parsed command line argument information.
 * @return NULL if no optional positional arguments configured, otherwise an
 * array of strings of length `countOptPositionalArgs(args)` 
 * owned by `args` and valid until `ArgsDestroy(args)`, 
 * of each optional positional argument passed by the client.
 */
char** getAllOptPositionalArgs(Args* args);

/**
 * @brief Query whether command line arguments include a specified flag.
 * 
 * @param[in] args Contains parsed command line argument information.
 * @param[in] id Specifies which flag to search for.
 * @return Flag with identifier `id` is found.
 */
bool hasFlag(Args* args, FlagArgId id);

/**
 * @brief Get all extra args passed after a specified flag.
 * 
 * If a flag expects arguments to come after it,
 * which is set using the `ArgFlags` flags `CRG_PLUS?ARG`,
 * this function can retrieve those following arguments.
 * 
 * For example, for --output "output_file", 
 * getFlagExtraArgs(args, output_id) returns a length-1 array
 * containing a pointer to "output_file".
 * 
 * @param[in] args Contains parsed command line argument information.
 * @param[in] id Specifies which flag to search for.
 * @return All arguments passed with the specified flag.
 */
char** getFlagExtraArgs(Args* args, FlagArgId id);


#endif // CARGPARSE_H
