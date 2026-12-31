# The safety net that wasn't there

glibc has a safety net called `_FORTIFY_SOURCE`. When a program is about to write past the end of a buffer, it steps in and kills the program before any damage is done.

I found a case where you build with Clang, ask for the strongest level, and the net quietly isn't there. No warning, no error. The overflow just happens.

This repo is the whole story: how I found it, how I proved it, the part where someone had beaten me to it by almost two years, and the patch that came out of it.

**Status: fixed and merged.** Version 4 of the patch went into glibc master on 31 December 2026 as commit [`fe05cb2c`](https://sourceware.org/git/?p=glibc.git;a=commit;h=fe05cb2c56dc2c2977a11821c38d57773ed5de82). [Bug 35247](https://sourceware.org/bugzilla/show_bug.cgi?id=35247) is closed as fixed, and the fix is due to ship in glibc 2.45.

## See it for yourself

You need Clang 21 or newer and GCC 16 or newer.

```sh
cd tools
clang -O2 -D_FORTIFY_SOURCE=3 repro_minimal.c -o repro && ./repro
gcc   -O2 -D_FORTIFY_SOURCE=3 repro_minimal.c -o repro && ./repro
```

Same code, same flags, two compilers:

| Built with | What happens |
|---|---|
| GCC | Overflow caught, program aborted (`SIGABRT`) |
| Clang | Overflow runs and crashes into a trap I set for it (`SIGSEGV`) |

`./run.sh` does the bigger comparison and prints both compilers side by side.

## So what's broken?

Three things have to line up:

1. You build with Clang.
2. The buffer's size lives in a struct field, marked with `counted_by`.
3. The buffer reaches `memcpy` through a function parameter.

That third one sounds rare. It isn't. A helper function that fills in a struct is about as ordinary as C gets.

When it happens, thirteen functions lose their check: `memcpy`, `memmove`, `mempcpy`, `memset`, `bcopy`, `bzero`, `explicit_bzero`, `memset_explicit`, `fread`, and the wide versions `wmemcpy`, `wmemmove`, `wmempcpy` and `wmemset`.

The reason is small and a bit annoying. Clang needs a hint to carry a buffer's size into glibc's wrapper functions. The first eight never had the hint. The four wide ones and `fread` had it, set to the wrong mode. Either way the answer comes back as "size unknown", and a check that doesn't know the size gets skipped.

## The trap

Reading the headers told me one thing and the assembly told me another, so I stopped trusting both and set a trap.

Put the buffer right at the end of a memory page. Make the next page off limits. Then overflow by a little and see how the program dies:

- `SIGABRT` means the safety net caught it.
- `SIGSEGV` means the write really happened and hit the wall.

No guessing. The way it crashes is the answer.

## Plot twist

I was hoping this was new. It wasn't.

Adrian Ratiu at Collabora had described the same problem in March 2025 and written a fix for it. The patch got one reply, went quiet, and never landed.

So I wrote to the list, credited Adrian, and offered to pick it up. Sam James replied within a couple of hours. Then Adrian wrote back:

> Feel free to send v2 and take authorship of the patch.

That's how a student ended up carrying a glibc patch.

## Four versions later

**v2** was Adrian's fix plus a regression test. Reviewers found problems, and they were right:

- Gabriel Ravier pointed out that `memmove` must allow overlapping buffers, which v2 got wrong.
- Gabriel also asked where `explicit_bzero` was covered. It wasn't. When I tested it, it had the same hole, and so did `memset_explicit`.

**v3** fixed all of that and came with a much stricter test. Adhemerval Zanella reviewed it within hours, ran it on six versions of Clang, and wrote "The patchset looks ok". The review also turned up one I had missed: `fread`.

**v4** went out the same night, with `fread` fixed and the fix and test in one patch. On current glibc master:

| | Clang | GCC |
|---|---|---|
| New test, without the fix | fails for all 13 functions | not run for v4 |
| New test, with the fix | passes | passes |
| glibc's own 18 fortify variants | 18/18 | 18/18 |

Adhemerval tested v4 on Clang 21, 22 and 23 and on GCC 16, replied "LGTM", and committed it about a day after I sent it. Nothing in the code had to change.

## Things I got wrong

- I thought GCC had the same bug. It didn't. I had forgotten `-D_GNU_SOURCE`, and the compiler had removed a write I never read back.
- I tested against a GitHub mirror of glibc that had stopped updating in January 2026. It looked current. It was eleven months old.
- I told the list that another function had the same cause as `fread`. It didn't, so I sent a correction the same evening.
- I spent a while hunting for a second bug, where the size is wrong instead of missing. Every case I tried was handled correctly.

## What this is not

It isn't a CVE. A missing check doesn't create an overflow, it just fails to stop one. It's a hole in a safety net, and worth fixing for exactly that reason.

## What's in here

| Path | What it is |
|---|---|
| [`tools/`](tools/) | The reproducers and the GCC vs Clang comparison |
| [`v2-patch/`](v2-patch/) | The first series I sent |
| [`v3-patch/`](v3-patch/) | The second series, exactly as sent |
| [`v4-patch/`](v4-patch/) | The patch that was merged, exactly as sent |
| [`correspondence/`](correspondence/) | My first email to the list |

## Credit

The original diagnosis and most of the fix are **Adrian Ratiu's**, based on earlier work by **George Burgess** with contributions from **Andrej Shadura**. **Adhemerval Zanella**, **Gabriel Ravier**, **Siddhesh Poyarekar** and **Sam James** gave their time on the list.

My part: finding the gap independently, proving it still ships, adding `explicit_bzero`, `memset_explicit` and `fread`, the regression test, and carrying it through review until it was merged.

I used AI tools along the way, including Claude, for guidance, earlier drafts and checking. The v3 cover letter and the v4 notes say how.

Made by [Muhammad Abdullah Maaz](https://github.com/krnlbash).
