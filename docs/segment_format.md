## Versioned Updates and Transaction Readiness

MemoriaDB uses append-only versioned updates.

A logical update does not overwrite an existing record.  
Instead, a new version is appended.

Example:

Old version:
content_id = 100

New version:
content_id = 101  
supersedes_content_id = 100  

The latest version is resolved using in-memory indexes.

This approach provides:

- Immutable storage
- Full history retention
- Simple write path
- Compatibility with append-only file design

---

### Transaction Readiness

Phase 1.5 does not implement full transactional semantics.

However, the design is intentionally compatible with future MVCC-style behavior.

Future extensions may include:

- Version visibility rules
- Transaction timestamps
- Snapshot isolation
- Concurrent readers and writers
- Conflict detection

---

### Phase 1.5 Behavior

- Writes are append-only
- Updates create new versions
- Latest version is resolved via indexes
- No transactional isolation guarantees yet

---

### Future Direction

Later phases may introduce:

- MVCC-style version visibility
- Transaction-aware reads and writes
- Version pruning and garbage collection (via compaction)

This ensures MemoriaDB can evolve toward transactional update semantics similar to modern append-only systems.