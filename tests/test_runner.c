#include <stdio.h>
#include <stdlib.h>
#include <string.h>

int tests_passed = 0;
int tests_failed = 0;
int assertions_passed = 0;
int assertions_failed = 0;

#define ASSERT_EQ(actual, expected) do { \
	if ((actual) != (expected)) { \
		fprintf(stderr, "  FAIL at %s:%d: expected %d, got %d\n", \
			__FILE__, __LINE__, (expected), (actual)); \
		assertions_failed++; \
	} else { \
		assertions_passed++; \
	} \
} while (0)

#define ASSERT_STREQ(actual, expected) do { \
	if (strcmp((actual), (expected)) != 0) { \
		fprintf(stderr, "  FAIL at %s:%d: expected \"%s\", got \"%s\"\n", \
			__FILE__, __LINE__, (expected), (actual)); \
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

#define ASSERT_FALSE(cond) do { \
	if ((cond)) { \
		fprintf(stderr, "  FAIL at %s:%d: expected false\n", \
			__FILE__, __LINE__); \
		assertions_failed++; \
	} else { \
		assertions_passed++; \
	} \
} while (0)

#define TEST(name) do { \
	printf("  test: %s ... ", #name); \
	fflush(stdout); \
	test_##name(); \
	printf("OK\n"); \
	tests_passed++; \
} while (0)

#define TEST_SKIP(name, reason) do { \
	printf("  test: %s ... SKIPPED (%s)\n", name, reason); \
	fflush(stdout); \
} while (0)

int main(void)
{
	printf("=== Whale Unit Tests ===\n\n");

	printf("Utility functions:\n");
	extern void test_generate_hostname(void);
	extern void test_generate_id(void);
	extern void test_safe_write(void);
	extern void test_write_file(void);
	TEST(generate_hostname);
	TEST(generate_id);
	TEST(safe_write);
	TEST(write_file);

	printf("\nConfig parsing:\n");
	extern void test_parse_args_basic(void);
	extern void test_parse_args_rootfs_required(void);
	extern void test_parse_args_all_options(void);
	extern void test_parse_args_bind_mounts(void);
	extern void test_parse_args_environment(void);
	extern void test_parse_args_capabilities(void);
	extern void test_parse_defaults(void);
	extern void test_config_defaults(void);
	TEST(parse_args_basic);
	TEST(parse_args_rootfs_required);
	TEST(parse_args_all_options);
	TEST(parse_args_bind_mounts);
	TEST(parse_args_environment);
	TEST(parse_args_capabilities);
	TEST(parse_defaults);
	TEST(config_defaults);

	printf("\n=== Results ===\n");
	printf("Tests:  %d passed, %d failed, %d total\n",
	       tests_passed, tests_failed, tests_passed + tests_failed);
	printf("Assertions: %d passed, %d failed, %d total\n",
	       assertions_passed, assertions_failed,
	       assertions_passed + assertions_failed);

	return tests_failed > 0 ? 1 : 0;
}
