/*
 * test.h — shared declarations for the syscall test suite.
 */

#ifndef _QRV_TEST_H
#define _QRV_TEST_H

void test_ok(const char *name);
void test_fail(const char *name, const char *detail);
void check(int cond, const char *name, const char *detail);

#endif
