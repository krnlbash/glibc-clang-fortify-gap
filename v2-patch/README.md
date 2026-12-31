# v2, the first series I sent

Sent to libc-alpha on 24 December 2026. Kept here for the record: [v3](../v3-patch/) replaces it.

| File | What it is |
|---|---|
| `v2-0000-cover-letter.patch` | Cover letter |
| `v2-0001-...patch` | Adrian Ratiu's March 2025 fix, rebased, with the original `Signed-off-by` and the earlier credits kept |
| `v2-0002-...patch` | The first version of the regression test |

## What review turned up

- `memmove` was marked `__restrict`, which promises the buffers never overlap. Overlapping is the whole point of `memmove`.
- The cover letter said the `explicit_bzero` family was covered. It wasn't.
- The new Clang versions of the functions had lost their "must not be NULL" marking.
- The test wrote 16 elements past the end and never checked that a normal write still works.

All four are fixed in v3.

I had also rebased it onto a GitHub mirror that stopped updating in January 2026, so "current master" in these files means eleven months old.
