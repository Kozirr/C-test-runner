#include <errno.h>
#include <signal.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <sys/types.h>
#include <sys/wait.h>
#include <unistd.h>

#define DEFAULT_TARGET_SOURCE "./roman_sum.c"
#define DEFAULT_TEST_CASE_FILE "./butdudu/tests/roman_sum_cases.txt"
#define TARGET_BINARY "/tmp/c_under_test_runner_bin"

#define MAX_CASES 256
#define LINE_BUF_SIZE 512
#define FIELD_SIZE 256
#define ACTUAL_BUF_SIZE 1024

typedef struct s_test_case
{
	int		line_no;
	char	input[FIELD_SIZE];
	char	expected[FIELD_SIZE];
}	TestCase;

typedef struct s_test_result
{
	int		passed;
	int		signaled;
	int		term_sig;
	int		exit_code;
	char	actual[ACTUAL_BUF_SIZE];
}	TestResult;

static void	strip_line_endings(char *line)
{
	size_t	len;

	len = strlen(line);
	while (len > 0 && (line[len - 1] == '\n' || line[len - 1] == '\r'))
	{
		line[len - 1] = '\0';
		len--;
	}
}

static void	normalize_stdout(char *out)
{
	size_t	len;

	len = strlen(out);
	if (len > 0 && out[len - 1] == '\n')
	{
		out[len - 1] = '\0';
		len--;
	}
	if (len > 0 && out[len - 1] == '\r')
		out[len - 1] = '\0';
}

static int	write_all(int fd, const char *buf, size_t len)
{
	size_t	written;

	written = 0;
	while (written < len)
	{
		ssize_t	n;

		n = write(fd, buf + written, len - written);
		if (n < 0)
		{
			if (errno == EINTR)
				continue ;
			return (-1);
		}
		written += (size_t)n;
	}
	return (0);
}

static int	read_all_into_buffer(int fd, char *buf, size_t buf_size)
{
	size_t	used;

	used = 0;
	while (1)
	{
		ssize_t	n;

		if (used >= buf_size - 1)
		{
			errno = EOVERFLOW;
			return (-1);
		}
		n = read(fd, buf + used, buf_size - 1 - used);
		if (n < 0)
		{
			if (errno == EINTR)
				continue ;
			return (-1);
		}
		if (n == 0)
			break ;
		used += (size_t)n;
	}
	buf[used] = '\0';
	return (0);
}

static void	print_usage(void)
{
	fprintf(stderr,
		"Usage: ./butdudu/c_test_runner [<source.c> <cases.txt>]\n");
}

static int	compile_target(const char *target_source)
{
	pid_t	pid;
	int		status;
	char	*argv[] = {
		"gcc",
		"-Wall",
		"-Wextra",
		"-Werror",
		(char *)target_source,
		"-o",
		(char *)TARGET_BINARY,
		NULL
	};

	pid = fork();
	if (pid < 0)
	{
		perror("fork (compile)");
		return (-1);
	}
	if (pid == 0)
	{
		execvp("gcc", argv);
		perror("execvp gcc");
		_exit(127);
	}
	if (waitpid(pid, &status, 0) < 0)
	{
		perror("waitpid (compile)");
		return (-1);
	}
	if (!WIFEXITED(status) || WEXITSTATUS(status) != 0)
	{
		if (WIFSIGNALED(status))
			fprintf(stderr,
				"Compile step failed for %s: gcc terminated by signal %d\n",
				target_source, WTERMSIG(status));
		else
			fprintf(stderr,
				"Compile step failed for %s: gcc exited with code %d\n",
				target_source, WEXITSTATUS(status));
		return (-1);
	}
	return (0);
}

static int	load_test_cases(const char *test_case_file, TestCase *cases, int *count)
{
	FILE	*fp;
	char	line[LINE_BUF_SIZE];
	int		line_no;
	int		case_count;

	fp = fopen(test_case_file, "r");
	if (fp == NULL)
	{
		perror("fopen test case file");
		fprintf(stderr, "Could not open %s\n", test_case_file);
		return (-1);
	}
	line_no = 0;
	case_count = 0;
	while (fgets(line, sizeof(line), fp) != NULL)
	{
		size_t	len;
		char	*sep;
		size_t	input_len;
		size_t	expected_len;

		line_no++;
		len = strlen(line);
		if (len == sizeof(line) - 1 && line[len - 1] != '\n' && !feof(fp))
		{
			fprintf(stderr, "Parse error (%s:%d): line exceeds %d bytes\n",
				test_case_file, line_no, LINE_BUF_SIZE - 1);
			fclose(fp);
			return (-1);
		}
		strip_line_endings(line);
		if (line[0] == '\0' || line[0] == '#')
			continue ;
		sep = strchr(line, '|');
		if (sep == NULL)
		{
			fprintf(stderr, "Parse error (%s:%d): missing '|'\n",
				test_case_file, line_no);
			fclose(fp);
			return (-1);
		}
		if (case_count >= MAX_CASES)
		{
			fprintf(stderr, "Parse error: too many test cases (max %d)\n",
				MAX_CASES);
			fclose(fp);
			return (-1);
		}
		*sep = '\0';
		input_len = strlen(line);
		expected_len = strlen(sep + 1);
		if (input_len >= FIELD_SIZE || expected_len >= FIELD_SIZE)
		{
			fprintf(stderr, "Parse error (%s:%d): field too long (max %d)\n",
				test_case_file, line_no, FIELD_SIZE - 1);
			fclose(fp);
			return (-1);
		}
		cases[case_count].line_no = line_no;
		memcpy(cases[case_count].input, line, input_len + 1);
		memcpy(cases[case_count].expected, sep + 1, expected_len + 1);
		case_count++;
	}
	if (ferror(fp))
	{
		perror("fgets test case file");
		fclose(fp);
		return (-1);
	}
	fclose(fp);
	if (case_count == 0)
	{
		fprintf(stderr, "Parse error: no test cases found in %s\n",
			test_case_file);
		return (-1);
	}
	*count = case_count;
	return (0);
}

static int	run_one_case(const TestCase *tc, TestResult *res)
{
	int		stdin_pipe[2];
	int		stdout_pipe[2];
	pid_t	pid;
	int		status;
	size_t	input_len;

	if (pipe(stdin_pipe) < 0)
	{
		perror("pipe stdin");
		return (-1);
	}
	if (pipe(stdout_pipe) < 0)
	{
		perror("pipe stdout");
		close(stdin_pipe[0]);
		close(stdin_pipe[1]);
		return (-1);
	}
	pid = fork();
	if (pid < 0)
	{
		perror("fork (test case)");
		close(stdin_pipe[0]);
		close(stdin_pipe[1]);
		close(stdout_pipe[0]);
		close(stdout_pipe[1]);
		return (-1);
	}
	if (pid == 0)
	{
		if (dup2(stdin_pipe[0], STDIN_FILENO) < 0)
		{
			perror("dup2 stdin");
			_exit(127);
		}
		if (dup2(stdout_pipe[1], STDOUT_FILENO) < 0)
		{
			perror("dup2 stdout");
			_exit(127);
		}
		close(stdin_pipe[0]);
		close(stdin_pipe[1]);
		close(stdout_pipe[0]);
		close(stdout_pipe[1]);
		execl(TARGET_BINARY, TARGET_BINARY, (char *)NULL);
		perror("execl target");
		_exit(127);
	}
	close(stdin_pipe[0]);
	close(stdout_pipe[1]);
	input_len = strlen(tc->input);
	if (write_all(stdin_pipe[1], tc->input, input_len) < 0
		|| write_all(stdin_pipe[1], "\n", 1) < 0)
	{
		perror("write child stdin");
		close(stdin_pipe[1]);
		close(stdout_pipe[0]);
		(void)waitpid(pid, &status, 0);
		return (-1);
	}
	if (close(stdin_pipe[1]) < 0)
	{
		perror("close stdin pipe write end");
		close(stdout_pipe[0]);
		(void)waitpid(pid, &status, 0);
		return (-1);
	}
	if (read_all_into_buffer(stdout_pipe[0], res->actual, sizeof(res->actual)) < 0)
	{
		if (errno == EOVERFLOW)
			fprintf(stderr, "Runner error: child stdout exceeded %d bytes\n",
				ACTUAL_BUF_SIZE - 1);
		else
			perror("read child stdout");
		close(stdout_pipe[0]);
		(void)waitpid(pid, &status, 0);
		return (-1);
	}
	if (close(stdout_pipe[0]) < 0)
	{
		perror("close stdout pipe read end");
		(void)waitpid(pid, &status, 0);
		return (-1);
	}
	if (waitpid(pid, &status, 0) < 0)
	{
		perror("waitpid (test case)");
		return (-1);
	}
	res->signaled = 0;
	res->term_sig = 0;
	res->exit_code = 0;
	if (WIFSIGNALED(status))
	{
		res->signaled = 1;
		res->term_sig = WTERMSIG(status);
	}
	else if (WIFEXITED(status))
		res->exit_code = WEXITSTATUS(status);
	normalize_stdout(res->actual);
	res->passed = (!res->signaled
			&& res->exit_code == 0
			&& strcmp(res->actual, tc->expected) == 0);
	return (0);
}

static void	print_case_result(int index, const TestCase *tc, const TestResult *res)
{
	if (res->passed)
	{
		printf("PASS case %d (line %d): input=\"%s\" expected=\"%s\"\n",
			index, tc->line_no, tc->input, tc->expected);
		return ;
	}
	printf("FAIL case %d (line %d)\n", index, tc->line_no);
	printf("  input:    \"%s\"\n", tc->input);
	printf("  expected: \"%s\"\n", tc->expected);
	printf("  actual:   \"%s\"\n", res->actual);
	if (res->signaled)
		printf("  child:    terminated by signal %d\n", res->term_sig);
	else if (res->exit_code != 0)
		printf("  child:    exited with code %d\n", res->exit_code);
}

int	main(int argc, char **argv)
{
	TestCase		cases[MAX_CASES];
	TestResult		result;
	int				case_count;
	int				i;
	int				failures;
	const char		*target_source;
	const char		*test_case_file;

	(void)signal(SIGPIPE, SIG_IGN);
	if (argc == 1)
	{
		target_source = DEFAULT_TARGET_SOURCE;
		test_case_file = DEFAULT_TEST_CASE_FILE;
	}
	else if (argc == 3)
	{
		target_source = argv[1];
		test_case_file = argv[2];
	}
	else
	{
		print_usage();
		return (2);
	}
	printf("Target: %s\n", target_source);
	printf("Cases:  %s\n", test_case_file);
	if (compile_target(target_source) != 0)
		return (2);
	if (load_test_cases(test_case_file, cases, &case_count) != 0)
		return (2);
	failures = 0;
	i = 0;
	while (i < case_count)
	{
		if (run_one_case(&cases[i], &result) != 0)
			return (2);
		print_case_result(i + 1, &cases[i], &result);
		if (!result.passed)
			failures++;
		i++;
	}
	printf("\nSummary: total=%d passed=%d failed=%d\n",
		case_count, case_count - failures, failures);
	if (failures != 0)
		return (1);
	return (0);
}
