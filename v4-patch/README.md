# v4, as sent and merged

Merged into glibc master on 31 December 2026 as [`fe05cb2c`](https://sourceware.org/git/?p=glibc.git;a=commit;h=fe05cb2c56dc2c2977a11821c38d57773ed5de82), with no code changes.

The exact file sent to libc-alpha on 29 December 2026 for [bug 35247](https://sourceware.org/bugzilla/show_bug.cgi?id=35247). It's [in the list archive](https://sourceware.org/pipermail/libc-alpha/2026-December/183589.html) too.

One patch this time: the fix and its test together. It applies to glibc master at commit `e60f6760`:

```sh
git am v4-0001-*.patch
```

## What changed since v3

Adhemerval Zanella reviewed v3 the same day I sent it, and tested it on Clang 18 to 23. v4 does what that review asked for:

- `fread` had the same problem, so it's fixed and tested too. That makes 13 functions.
- The fix and the test are one patch.
- The test is called `tst-fortify-counted-by`, because it runs on GCC as well.
- It no longer sets `LIBC_FATAL_STDERR_`, which glibc stopped reading.
- The commit message now mentions two side effects for Clang users.
