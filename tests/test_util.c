#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <unistd.h>
#include <sys/stat.h>
#include <sys/types.h>

#include "../src/util.h"

/* These are declared in the test runner */
extern int assertions_passed;
extern int assertions_failed;

#define ASSERT_EQ(actual, expected) do { \
	if ((actual) != (expected)) { \
		fprintf(stderr, "  FAIL at %s:%d: expected %ld, got %ld\n", \
			__FILE__, __LINE__, (long)(expected), (long)(actual)); \
		assertions_failed++; \
	} else { \
		assertions_passed++; \
	} \
} while (0)

#define ASSERT_TRUE(cond) do { \
	if (!(cond)) { \
		fprintf(stderr, "  FAIL at %s:%d: expected true\n", \
			__FILE__, __LINE__); \
		assertions_failed++; \
	} else { \
		assertions_passed++; \
	} \
} while (0)

#define ASSERT_GT(a, b) do { \
	if ((a) <= (b)) { \
		fprintf(stderr, "  FAIL at %s:%d: %ld <= %ld\n", \
			__FILE__, __LINE__, (long)(a), (long)(b)); \
		assertions_failed++; \
	} else { \
		assertions_passed++; \
	} \
} while (0)

void test_generate_hostname(void)
{
	char buf[256];
	int rc = generate_hostname(buf, sizeof(buf));
	ASSERT_EQ(rc, 0);
	ASSERT_GT(strlen(buf), 0);
	/* Should contain a hyphen (timestamp-separator) */
	ASSERT_TRUE(strchr(buf, '-') != NULL);
	/* Should match pattern like "12345-something" */
	ASSERT_TRUE(strlen(buf) > 5);
	/* Multiple calls should produce different results */
	char buf2[256];
	generate_hostname(buf2, sizeof(buf2));
	/* They may or may not differ (race condition), just verify both are valid */
	ASSERT_TRUE(strlen(buf2) > 5);
	ASSERT_TRUE(strchr(buf2, '-') != NULL);

	/* Test with small buffer */
	char small[4];
	rc = generate_hostname(small, sizeof(small));
	ASSERT_EQ(rc, 0);
	/* Should be truncated to 3 chars + null */
	ASSERT_EQ(strlen(small), 3);
}

void test_generate_id(void)
{
	char buf[65];
	int rc = generate_id(buf, sizeof(buf));
	ASSERT_EQ(rc, 0);
	/* Should be 32 hex characters */
	ASSERT_EQ(strlen(buf), 32);
	/* Should only contain hex digits */
	for (size_t i = 0; buf[i]; i++) {
		ASSERT_TRUE((buf[i] >= '0' && buf[i] <= '9') ||
			    (buf[i] >= 'a' && buf[i] <= 'f'));
	}
	/* Multiple calls should produce different IDs */
	char buf2[65];
	generate_id(buf2, sizeof(buf2));
	/* Extremely unlikely to collide */
	ASSERT_TRUE(strcmp(buf, buf2) != 0);
}

void test_safe_write(void)
{
	/* Test safe write to pipe */
	int pipefd[2];
	ASSERT_EQ(pipe(pipefd), 0);

	const char *msg = "hello world";
	int rc = safe_write(pipefd[1], msg, strlen(msg));
	ASSERT_EQ(rc, 0);
	close(pipefd[1]);

	char buf[64] = {0};
	int n = safe_read(pipefd[0], buf, sizeof(buf) - 1);
	ASSERT_GT(n, 0);
	ASSERT_EQ(strcmp(buf, "hello world"), 0);

	close(pipefd[0]);

	/* Test safe write to invalid fd */
	rc = safe_write(-1, msg, strlen(msg));
	ASSERT_EQ(rc, -1);
}

void test_write_file(void)
{
	char tmpl[] = "/tmp/whale-test-XXXXXX";
	int fd = mkstemp(tmpl);
	ASSERT_GT(fd, -1);
	close(fd);

	/* Write to the file */
	int rc = write_file(tmpl, "test content");
	ASSERT_EQ(rc, 0);

	/* Verify content */
	FILE *f = fopen(tmpl, "r");
	ASSERT_TRUE(f != NULL);
	char buf[64] = {0};
	ASSERT_TRUE(fgets(buf, sizeof(buf), f) != NULL);
	ASSERT_EQ(strcmp(buf, "test content"), 0);
	fclose(f);
	unlink(tmpl);

	/* Test writing to non-existent directory (should fail) */
	rc = write_file("/nonexistent/path/file", "data");
	ASSERT_EQ(rc, -1);
}
