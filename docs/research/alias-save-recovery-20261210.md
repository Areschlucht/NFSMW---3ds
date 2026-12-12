# Alias saving and surviving career files

The user reported that the software keyboard opens but creating an alias
fails, after removing an older profile. The exact original error text is not
available; this change does not establish that every reported map-load error
has the same cause.

The existing alias, NCS and NPS writers used `rename(primary, backup)` even
when the backup already existed. Host POSIX rename can replace a destination;
the pinned SDK emulates replacement by deleting an existing destination and
retrying `FSUSER_RenameFile` (confirmed in `archive_rename` disassembly).
Thus an existing backup alone is not a confirmed explanation for the user
failure. The new code avoids relying on that delete-and-retry fallback and
keeps prior backup contents instead of replacing them.
The new shared publisher first moves an existing backup to an unused numbered
archive path, then moves the primary to the now-absent backup path, and finally
publishes the fully written pending file. The NPS writer retains its existing
decode/identity verification before publication. No existing save is unlinked
to make a rename succeed. If final publication fails, rollback uses absent
destinations. Older backups remain available on disk.

Alias loading also now distinguishes a valid recovered backup from an
unrecoverable alias list. Previously an invalid primary could set the blocked
flag, and successfully loading the backup did not clear it. A valid recovered
alias list can now be saved while preserving both older files. This is separate
from the deliberate read-only recovery policy for career payloads, which this
change does not bypass.

Deleting the alias index manually can lose its monotonic ID counter while
leaving career files behind. Before creating an alias, scan existing
`career-XXXXXXXX.*` filenames and reserve those IDs. This prevents a new alias
from attaching to an unrelated old career. File contents are not changed or
migrated, and an unreadable directory fails safely. Invalid/duplicate names
continue to be rejected explicitly.

`tests/test_alias_files.py` compiles the storage implementation with ASan/UBSan
and wraps rename to reject any existing destination as a stricter stress test,
not a claim that the pinned SDK lacks its replacement fallback. It exercises repeated
saves, archived backup retention, injected publication failure and rollback,
corrupt-primary/valid-backup recovery, missing primary, and reservation of a
surviving career ID without changing its payload. The streamed SDK build passes.

The update retains the visible map failure reason and SD diagnostic introduced
in the preceding build. A physical **car profile** binding/identity error is
distinct from an alias index or career-save error; do not delete aliases to
repair asset bindings or remove validation to let incompatible data through.
Physical-console verification remains pending.

The alias error notice now includes the storage stage and errno. Read/write
permissions, SD errors, duplicate names and the reported physical-profile
validation remain possible separate causes until the actual console reports
its precise failure. Do not describe this update as a confirmed map-load fix.
