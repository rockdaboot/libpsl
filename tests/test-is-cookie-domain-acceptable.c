/*
 * SPDX-License-Identifier: MIT
 *
 * See the LICENSE file in the root directory for details and copyrights.
 *
 * This file is part of libpsl.
 *
 * Test case for psl_is_cookie_doamin_acceptable()
 *
 */

#if HAVE_CONFIG_H
# include <config.h>
#endif

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include <libpsl.h>
#include "common.h"

#define countof(a) (sizeof(a)/sizeof(*(a)))

static int
	ok,
	failed;

static void test_psl(void)
{
	static const struct test_data {
		const char
			*request_domain,
			*cookie_domain;
		int
			result;
	} test_data[] = {
		{ "www.dkg.forgot.his.name", "www.dkg.forgot.his.name", 1 },
		{ "www.dkg.forgot.his.name", "dkg.forgot.his.name", 1 },
		{ "www.dkg.forgot.his.name", "forgot.his.name", 0 },
		{ "www.dkg.forgot.his.name", "his.name", 0 },
		{ "www.dkg.forgot.his.name", "name", 0 },
		{ "www.his.name", "www.his.name", 1 },
		{ "www.his.name", "his.name", 1 },
		{ "www.his.name", "name", 0 },
		{ "www.example.com", "www.example.com", 1 },
		{ "www.example.com", "wwww.example.com", 0 },
		{ "www.example.com", "example.com", 1 },
		{ "www.example.com", "com", 0 }, /* not accepted by normalization (PSL rule 'com') */
		{ "www.example.com", "example.org", 0 },
		{ "notsite.example", "site.example", 0 }, /* matching text must begin at a label boundary */
		{ "www.sa.gov.au", "sa.gov.au", 0 }, /* not accepted by normalization  (PSL rule '*.ar') */
		{ "www.educ.ar", "educ.ar", 1 }, /* PSL exception rule '!educ.ar' */
		{ "www.xxx.ck", "xxx.ck", 0 }, /* PSL wildcard rule '*.ck' */
		{ "www.xxx.ck.", "xxx.ck.", 0 }, /* same with trailing dot */
		{ "www.xxx.yokohama.jp", "xxx.yokohama.jp", 0 }, /* PSL wildcard rule '*.yokohama.jp' */
		{ "www.xxx.yokohama.jp.", "xxx.yokohama.jp.", 0 }, /* same with trailing dot */
#if defined(WITH_LIBIDN) || defined(WITH_LIBIDN2) || defined(WITH_LIBICU) || defined(WITH_LIBICUCORE) || defined(WITH_LIBICU_WIN)
		{ "www.xxx.\302\255ck", "xxx.\302\255ck", 0 }, /* U+00AD (soft hyphen) is dropped by the IDNA mapping, so this is xxx.ck */
#endif
		/* RFC6265 5.1.3: Having IP addresses, request and domain IP must be identical */
		{ "192.1.123.2", ".1.123.2", 0 }, /* IPv4 address, partial match */
		{ "192.1.123.2", "192.1.123.2", 1 }, /* IPv4 address, full match */
		{ "192.1.123.2.", "1.123.2.", 0 }, /* IPv4 address with trailing dot, partial match */
		{ "192.1.123.2.", "192.1.123.2.", 1 }, /* IPv4 address with trailing dot, full match */
		{ "::1", "::1", 1 }, /* IPv6 address, full match */
		{ "2a00:1450:4013:c01::8b", ":1450:4013:c01::8b", 0 }, /* IPv6 address, partial match */
		{ "::ffff:192.1.123.2", "::ffff:192.1.123.2", 1 }, /* IPv6 address dotted-quad, full match */
		{ "::ffff:192.1.123.2", ".1.123.2", 0 }, /* IPv6 address dotted-quad, partial match */
		{ NULL, ".1.123.2", 0 },
		{ "hiho", NULL, 0 },
	};
	unsigned it;
	psl_ctx_t *psl;

	psl = psl_load_file(PSL_FILE);

	printf("loaded %d suffixes and %d exceptions\n", psl_suffix_count(psl), psl_suffix_exception_count(psl));

	for (it = 0; it < countof(test_data); it++) {
		const struct test_data *t = &test_data[it];
		int result = psl_is_cookie_domain_acceptable(psl, t->request_domain, t->cookie_domain);

		if (result == t->result) {
			ok++;
		} else {
			failed++;
			printf("psl_is_cookie_domain_acceptable(%s, %s)=%d (expected %d)\n",
				t->request_domain, t->cookie_domain, result, t->result);
		}
	}

	/* A label longer than 65535 bytes must not truncate the suffix
	 * length: '<huge>.ck' is a public suffix via the '*.ck' wildcard
	 * rule, so it must not be acceptable as a cookie domain. */
	{
		size_t label_len = 70000;
		char *cookie_domain = malloc(label_len + sizeof(".ck"));
		char *request_domain = malloc(label_len + sizeof("www..ck"));

		if (cookie_domain && request_domain) {
			int result;

			memset(cookie_domain, 'a', label_len);
			memcpy(cookie_domain + label_len, ".ck", sizeof(".ck"));
			memcpy(request_domain, "www.", 4);
			memset(request_domain + 4, 'a', label_len);
			memcpy(request_domain + 4 + label_len, ".ck", sizeof(".ck"));

			result = psl_is_cookie_domain_acceptable(psl, request_domain, cookie_domain);
			if (result == 0) {
				ok++;
			} else {
				failed++;
				printf("psl_is_cookie_domain_acceptable(www.<70000-byte label>.ck, <70000-byte label>.ck)=%d (expected 0)\n",
					result);
			}
		} else {
			failed++;
			printf("out of memory in long-label test\n");
		}
		free(cookie_domain);
		free(request_domain);
	}

	/* do checks to cover more code paths in libpsl */
	psl_is_cookie_domain_acceptable(NULL, "example.com", "example.com");

	psl_free(psl);
}

int main(int argc, const char * const *argv)
{
	/* if VALGRIND testing is enabled, we have to call ourselves with valgrind checking */
	if (argc == 1) {
		const char *valgrind = getenv("TESTS_VALGRIND");

		if (valgrind && *valgrind) {
			return run_valgrind(valgrind, argv[0]);
		}
	}

	test_psl();

	if (failed) {
		printf("Summary: %d out of %d tests failed\n", failed, ok + failed);
		return 1;
	}

	printf("Summary: All %d tests passed\n", ok + failed);
	return 0;
}
