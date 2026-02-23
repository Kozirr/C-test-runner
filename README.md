# C Test Runner

This README explains how to use the test runner step by step.

The tester is a small C program that:

- compiles a target C source file with `gcc`
- runs test cases by sending input through `stdin`
- captures the program output from `stdout`
- compares the output to the expected result
- prints `PASS` / `FAIL` for each case
- prints a final summary

It works in:

- default mode (tests a source file with the default case file)
- dynamic mode (you choose the source file and the case file)

## What This Tester Can Test (Current Version)

This tester is designed for simple single-file C programs that follow this pattern:

- the target program reads input from `stdin`
- the target program writes output to `stdout`
- each test case uses one input line and one expected output line

The tester compares output exactly after removing one trailing newline from the program output (and a trailing `\r` if present after that).

The target file is compiled with:

```bash
gcc -Wall -Wextra -Werror <source.c> -o /tmp/c_under_test_runner_bin
```

## Folder Structure (Important Paths)

Relevant files in this project:

```text
.
├── c_test_runner.c
├── c_test_runner
├── README.md
└── tests
    └── roman_sum_cases.txt
```

What each file is:

- `c_test_runner.c`: source code of the tester
- `c_test_runner`: compiled tester executable (binary)
- `tests/roman_sum_cases.txt`: default test case file used in default mode

## Prerequisites (Beginner-Friendly)

You need:

- a Linux/Unix-like terminal (bash is fine)
- `gcc` installed and available in `PATH`
- permission to run executables in this folder

### Check your environment

Run these commands from a terminal:

```bash
gcc --version
pwd
ls
```

What to expect:

- `gcc --version` should print a compiler version
- `pwd` should show your current folder path
- `ls` should show files like `c_test_runner.c`, `tests`, and `README.md`

If you see `command not found`:

- for `gcc`: install GCC (your system does not currently have the compiler in PATH)
- for `ls`/`pwd`: your shell environment is unusual; use a standard terminal shell (bash)

## Step 1: Open a Terminal in the Project Root

All commands in this README assume you are in the project root directory (the directory that contains `c_test_runner.c` and the `tests/` folder).

You can confirm with:

```bash
pwd
ls
```

You should see:

- `c_test_runner.c`
- `tests/`
- `README.md`

## Step 2: Compile the Tester

Compile the tester source file into an executable:

```bash
gcc -Wall -Wextra -Werror c_test_runner.c -o c_test_runner
```

What this does:

- `gcc` compiles the tester
- `-Wall -Wextra -Werror` enables strict warnings and treats warnings as errors
- `-o c_test_runner` writes the compiled executable to `c_test_runner`

### Confirm the binary exists

```bash
ls -l c_test_runner
```

If this file exists, the tester is ready to run.

Important:

- If you edit `c_test_runner.c`, you should re-run the compile command above so the executable includes your changes.

## Step 3: Run the Tester in Default Mode

Default mode uses built-in default paths:

- test file: `./tests/roman_sum_cases.txt`

Run it with:

```bash
./c_test_runner
```

### What output looks like

The tester prints:

- the target path
- the case file path
- one `PASS` or `FAIL` line per test case
- a final summary

Example shape of output:

```text
Target: ./target.c
Cases:  ./tests/roman_sum_cases.txt
PASS case 1 (line 2): input="III+IV" expected="VII"
PASS case 2 (line 3): input="I+I" expected="II"
...

Summary: total=15 passed=15 failed=0
```

If a test fails, you will see a `FAIL` block with:

- input
- expected output
- actual output
- child exit details (if the tested program crashed or returned non-zero)

## Step 4: Run the Tester in Dynamic Mode (Choose Source and Case File)

You can test another source file and/or another case file by passing two arguments:

```bash
./c_test_runner <source.c> <cases.txt>
```

### Example: Custom source and test file

```bash
./c_test_runner ./target.c ./tests/roman_sum_cases.txt
```

### Example: Custom source file with custom test file

```bash
./c_test_runner ./target.c /tmp/my_cases.txt
```

### Important path behavior

- Paths are used exactly as you type them.
- Relative paths are resolved from your current working directory.
- In this README, commands assume you are running from the project root.

## Test Case File Format (Very Important)

Each test case file must use this format:

- one test case per line
- syntax: `INPUT|EXPECTED`

The first `|` is the separator between input and expected output.

### Valid examples

```text
# This is a comment
III+IV|VII
IX+I|X

# Blank lines are allowed
M+M|MM
```

### Invalid examples

```text
III+IV VII
```

This is invalid because it is missing the `|` separator.

Other invalid cases include:

- a line longer than the runner limit (see limits section)
- more than 256 test cases in one file
- input field longer than 255 characters
- expected field longer than 255 characters

### Notes about spaces

The runner does not trim spaces around values.

That means these are different:

- `III+IV|VII`
- `III+IV |VII`
- `III+IV| VII`

Spaces are treated as real characters and may cause tests to fail.

### Input newline behavior

For each test case:

- the runner sends the `INPUT` text to the program
- then it sends one newline (`\n`)

So the tested program receives the input as a normal single terminal line.

## How Output Matching Works (Exact Behavior)

The runner captures everything your program prints to `stdout`.

Before comparing to `EXPECTED`, it:

- removes one trailing newline (`\n`) if present
- then removes a trailing carriage return (`\r`) if present

After that, the comparison is exact.

### Practical consequences

These can cause failures:

- extra spaces
- extra debug `printf` output
- wrong uppercase/lowercase letters
- extra text like `Result: `

Example:

- expected: `VII`
- actual: `VII ` (extra space) -> fail
- actual: `VII\nOK` -> fail

## Exit Codes (Useful for Scripts)

The tester returns these exit codes:

- `0` = all tests passed
- `1` = one or more tests failed
- `2` = runner error (usage error, compile failure, parse error, or internal runner error)

### Check the last exit code

Run the tester, then:

```bash
echo $?
```

### Example: Use in a shell `if`

```bash
if ./butdudu/c_test_runner; then
  echo "All tests passed"
else
  echo "Tests failed or runner error"
fi
```

## Step-by-Step: Create a Custom Test File

This is a simple way to make a small custom test file for debugging.

### 1. Create the file with `printf`

```bash
printf '# My custom tests\nIII+IV|VII\nIX+I|X\n' > /tmp/my_cases.txt
```

What this does:

- creates `/tmp/my_cases.txt`
- writes a comment line and two test cases into it

### 2. (Optional) View the file contents

```bash
cat /tmp/my_cases.txt
```

### 3. Run the tester using the custom file

```bash
./c_test_runner ./target.c /tmp/my_cases.txt
```

### 4. Read the summary

Look for the final line:

```text
Summary: total=... passed=... failed=...
```

## Common Errors and Troubleshooting (Step-by-Step)

This section explains common messages, what they mean, and how to fix them.

### 1. Usage error

Message:

```text
Usage: ./c_test_runner [<source.c> <cases.txt>]
```

What it means:

- you passed the wrong number of arguments

Valid commands are only:

- `./c_test_runner`
- `./c_test_runner <source.c> <cases.txt>`

How to fix:

1. Re-run with no arguments for default mode, or
2. Re-run with exactly two arguments (source + case file)

### 2. Compile step failed

Typical message:

```text
Compile step failed for ./some_file.c: gcc exited with code ...
```

What it means:

- the runner tried to compile your target source, but compilation failed

Common causes:

- wrong source file path
- syntax errors in the source code
- warnings treated as errors because the runner uses `-Werror`
- `gcc` not installed / not found

How to diagnose:

1. Check the path you passed exists:
   ```bash
   ls -l ./some_file.c
   ```
2. Read the compiler error text printed above the failure message.
3. Try compiling manually with the same flags:
   ```bash
   gcc -Wall -Wextra -Werror ./some_file.c -o /tmp/manual_test_bin
   ```

How to fix:

- correct the file path
- fix compile errors/warnings in the source
- install/configure `gcc` if missing

### 3. Could not open test case file

Typical message:

```text
Could not open /path/to/cases.txt
```

What it means:

- the runner could not open the test file you requested

Common causes:

- wrong path
- file does not exist
- permission issue

How to diagnose:

```bash
ls -l /path/to/cases.txt
```

How to fix:

- correct the path
- create the file
- fix permissions if necessary

### 4. Parse error: missing `|`

Typical message:

```text
Parse error (...:LINE): missing '|'
```

What it means:

- a test line does not match `INPUT|EXPECTED`

How to diagnose:

1. Open the file
2. Go to the line number shown in the error
3. Check that the line contains a `|` separator

How to fix:

- change lines like:
  - `III+IV VII`
- into:
  - `III+IV|VII`

### 5. Parse error: no test cases found

Typical message:

```text
Parse error: no test cases found in ...
```

What it means:

- the file has no usable test cases

This can happen if the file is:

- empty
- only comments (`# ...`)
- only blank lines

How to fix:

- add at least one valid test case line like `III+IV|VII`

### 6. Tests fail unexpectedly

Symptoms:

- `FAIL case ...`
- `actual` output does not match what you expected

Common causes:

- extra spaces in your program output
- extra debug output (`printf("debug...")`)
- wrong expected value in the case file
- program exits with non-zero code
- wrong capitalization (`vii` vs `VII`)

How to diagnose (recommended steps):

1. Read the `expected` and `actual` lines in the failure output carefully.
2. Look for spaces or extra text.
3. Run your program manually with the same input:
   ```bash
   printf 'III+IV\n' | ./roman_sum
   ```
4. Check your test file line for typos.
5. Remove debug prints from the target program and run again.

## Limits and Current Constraints (Current Implementation)

These are built-in limits in the current version of the tester:

- maximum number of test cases: `256`
- maximum test file line length: `511` characters (plus terminating `\0` in the buffer)
- maximum input field length: `255` characters
- maximum expected field length: `255` characters
- maximum captured stdout size per test: `1023` bytes

If you exceed these limits, the runner may return a parse error or runner error.

## Tips and Best Practices (Beginner Workflow)

- Keep your main/default test suite in `butdudu/tests/`.
- Create small custom test files while debugging one issue.
- Let the runner compile the target program for test runs (it does this automatically).
- Remove debug `printf` statements before final verification.
- Add edge cases to your test file once basic cases pass.
- Run in default mode first, then use dynamic mode for experiments.

## How the Tester Works (Short Version)

You do not need to know internals to use it, but this helps explain the behavior:

1. The tester compiles your target source file with `gcc`.
2. For each test case, it starts the target program as a child process.
3. It sends the test input to the child through a pipe (`stdin`).
4. It reads the child output from another pipe (`stdout`).
5. It compares the output to the expected text and prints `PASS` or `FAIL`.

## Quick Reference (Commands)

### Compile the tester

```bash
gcc -Wall -Wextra -Werror c_test_runner.c -o c_test_runner
```

### Run default tests

```bash
./c_test_runner
```

### Run with custom source and test file

```bash
./c_test_runner ./target.c ./tests/roman_sum_cases.txt
```

### Check exit code

```bash
echo $?
```
