# v3, as sent

[v4](../v4-patch/) replaces this one. It's kept here for the record.

These are the exact files sent to libc-alpha on 29 December 2026 for [bug 35247](https://sourceware.org/bugzilla/show_bug.cgi?id=35247).

| File | What it does |
|---|---|
| `v3-0000-cover-letter.patch` | Explains the series, what changed since v2, and how it was tested |
| `v3-0001-...patch` | The fix, in three header files |
| `v3-0002-...patch` | The regression test, `debug/tst-fortify-clang-counted-by.c` |

They apply to glibc master at commit `4312f67e`:

```sh
git am v3-0001-*.patch v3-0002-*.patch
```

## diagnostics/

An early draft that has **not** been sent. It holds the compile-time warning changes from Adrian Ratiu's original patch, split out so the fix can be reviewed on its own. It needs its own round of testing first.
