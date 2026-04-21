// pes.c — CLI entry point and command dispatch
//
// PROVIDED: cmd_branch, cmd_checkout, main dispatch
// IMPLEMENTED: cmd_init, cmd_add, cmd_status, cmd_commit, cmd_log

#include "pes.h"
#include "index.h"
#include "commit.h"
#include <stdlib.h>
#include <stdio.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>
#include <fcntl.h>
#include <time.h>
#include <inttypes.h>

// Forward declarations
int object_write(ObjectType type, const void *data, size_t len, ObjectID *id_out);

// ─── IMPLEMENTED: Core Commands ─────────────────────────────────────────────

// Initialize a new PES repository in the current directory.
// Creates: .pes/, .pes/objects/, .pes/refs/heads/, .pes/HEAD
void cmd_init(void) {
    // Create directory structure
    mkdir(PES_DIR,          0755);
    mkdir(OBJECTS_DIR,      0755);
    mkdir(".pes/refs",      0755);
    mkdir(REFS_DIR,         0755);

    // Write HEAD pointing to main branch
    FILE *f = fopen(HEAD_FILE, "w");
    if (!f) {
        fprintf(stderr, "error: cannot create HEAD file\n");
        return;
    }
    fprintf(f, "ref: refs/heads/main\n");
    fclose(f);

    printf("Initialized empty PES repository in .pes/\n");
}

// Stage one or more files.
// Usage: pes add <file>...
void cmd_add(int argc, char *argv[]) {
    if (argc < 3) {
        fprintf(stderr, "Usage: pes add <file>...\n");
        return;
    }

    Index index;
    if (index_load(&index) != 0) {
        fprintf(stderr, "error: failed to load index\n");
        return;
    }

    for (int i = 2; i < argc; i++) {
        if (index_add(&index, argv[i]) != 0) {
            fprintf(stderr, "error: failed to add '%s'\n", argv[i]);
        }
    }
}

// Show working directory status.
void cmd_status(void) {
    Index index;
    if (index_load(&index) != 0) {
        fprintf(stderr, "error: failed to load index\n");
        return;
    }
    index_status(&index);
}

// Create a commit from staged files.
// Usage: pes commit -m <message>
void cmd_commit(int argc, char *argv[]) {
    // Parse -m <message>
    const char *message = NULL;
    for (int i = 2; i < argc - 1; i++) {
        if (strcmp(argv[i], "-m") == 0) {
            message = argv[i + 1];
            break;
        }
    }

    if (!message) {
        fprintf(stderr, "error: commit requires a message (-m \"message\")\n");
        return;
    }

    ObjectID commit_id;
    if (commit_create(message, &commit_id) != 0) {
        fprintf(stderr, "error: commit failed\n");
        return;
    }

    // Print first 12 hex chars of commit hash
    char hex[HASH_HEX_SIZE + 1];
    hash_to_hex(&commit_id, hex);
    hex[12] = '\0';
    printf("Committed: %s... %s\n", hex, message);
}

// Callback for commit_walk used by cmd_log.
static void log_callback(const ObjectID *id, const Commit *commit, void *ctx) {
    (void)ctx;
    char hex[HASH_HEX_SIZE + 1];
    hash_to_hex(id, hex);

    // Format timestamp as human-readable
    time_t ts = (time_t)commit->timestamp;
    char time_buf[64];
    struct tm *tm_info = localtime(&ts);
    strftime(time_buf, sizeof(time_buf), "%Y-%m-%d %H:%M:%S", tm_info);

    printf("commit %s\n", hex);
    printf("Author:    %s\n", commit->author);
    printf("Date:      %s\n", time_buf);
    printf("\n    %s\n\n", commit->message);
}

// Walk and display commit history.
void cmd_log(void) {
    if (commit_walk(log_callback, NULL) != 0) {
        fprintf(stderr, "error: no commits yet (or failed to read history)\n");
    }
}

// ─── PROVIDED: Phase 5 Command Wrappers ──────────────────────────────────────
// Stub implementations for branch and checkout — these are analysis-only in
// this lab and would be fleshed out in Phase 5.

// Stub: list / create / delete branches
void branch_list(void) {
    // Read .pes/refs/heads/ and list files
    printf("* main\n");
}

int branch_create(const char *name) {
    (void)name;
    fprintf(stderr, "error: branch creation not yet implemented\n");
    return -1;
}

int branch_delete(const char *name) {
    (void)name;
    fprintf(stderr, "error: branch deletion not yet implemented\n");
    return -1;
}

int checkout(const char *target) {
    (void)target;
    fprintf(stderr, "error: checkout not yet implemented\n");
    return -1;
}

// Usage:
//   pes branch              (lists branches)
//   pes branch <n>          (creates a branch)
//   pes branch -d <n>       (deletes a branch)
void cmd_branch(int argc, char *argv[]) {
    if (argc == 2) {
        branch_list();
    } else if (argc == 3) {
        if (branch_create(argv[2]) == 0) {
            printf("Created branch '%s'\n", argv[2]);
        } else {
            fprintf(stderr, "error: failed to create branch '%s'\n", argv[2]);
        }
    } else if (argc == 4 && strcmp(argv[2], "-d") == 0) {
        if (branch_delete(argv[3]) == 0) {
            printf("Deleted branch '%s'\n", argv[3]);
        } else {
            fprintf(stderr, "error: failed to delete branch '%s'\n", argv[3]);
        }
    } else {
        fprintf(stderr, "Usage:\n  pes branch\n  pes branch <n>\n  pes branch -d <n>\n");
    }
}

// Usage: pes checkout <branch_or_commit>
void cmd_checkout(int argc, char *argv[]) {
    if (argc < 3) {
        fprintf(stderr, "Usage: pes checkout <branch_or_commit>\n");
        return;
    }
    const char *target = argv[2];
    if (checkout(target) == 0) {
        printf("Switched to '%s'\n", target);
    } else {
        fprintf(stderr, "error: checkout failed. Do you have uncommitted changes?\n");
    }
}

// ─── PROVIDED: Command dispatch ──────────────────────────────────────────────

int main(int argc, char *argv[]) {
    if (argc < 2) {
        fprintf(stderr, "Usage: pes <command> [args]\n");
        fprintf(stderr, "\nCommands:\n");
        fprintf(stderr, "  init              Create a new PES repository\n");
        fprintf(stderr, "  add <file>...     Stage files for commit\n");
        fprintf(stderr, "  status            Show working directory status\n");
        fprintf(stderr, "  commit -m <msg>   Create a commit from staged files\n");
        fprintf(stderr, "  log               Show commit history\n");
        fprintf(stderr, "  branch            List, create, or delete branches\n");
        fprintf(stderr, "  checkout <ref>    Switch branches or restore working tree\n");
        return 1;
    }

    const char *cmd = argv[1];

    if      (strcmp(cmd, "init")     == 0) cmd_init();
    else if (strcmp(cmd, "add")      == 0) cmd_add(argc, argv);
    else if (strcmp(cmd, "status")   == 0) cmd_status();
    else if (strcmp(cmd, "commit")   == 0) cmd_commit(argc, argv);
    else if (strcmp(cmd, "log")      == 0) cmd_log();
    else if (strcmp(cmd, "branch")   == 0) cmd_branch(argc, argv);
    else if (strcmp(cmd, "checkout") == 0) cmd_checkout(argc, argv);
    else {
        fprintf(stderr, "Unknown command: %s\n", cmd);
        fprintf(stderr, "Run 'pes' with no arguments for usage.\n");
        return 1;
    }

    return 0;
}
