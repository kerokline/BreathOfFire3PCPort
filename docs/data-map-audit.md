# Stored bytes to the functions that touch them: two audits to run later

**Status:** PROPOSED (2026-12-13, the owner's ask; IDEAS I80). Nothing is
built and nothing here is measured but the inventory in section 1. Written
after ROM Editor 2.2a was read ([`rom-editor-v21.md`](rom-editor-v21.md) 7
and 8): that reading showed we can say what an edited disc byte is, and what
a function reads, but only one question at a time and by hand.

The owner (2026-12-13): "a map of various bytes through to functions that
touch them. Like an emi table/list/etc to function map. So that we could go
forward and backward from usage to stored form."

Two pieces of work. Section 2 is a set of **code audits** that need no new
tool: each is a reading session with a list as its result. Section 3 is the
**deeper audit**: one generated map, and the tool that answers both
directions from it.

## 1. What the map can stand on (inventory, 2026-12-13)

Every link of the chain exists already, each in its own file and form.

| Link | Held as | Covers |
|---|---|---|
| Disc file, section, offset -> PC `.data` address | `exe_maps/<build>.tsv` segments, `recipes/exe-places.tsv`, `recipes/exe-imm.tsv`, `recipes/exe-layout.tsv` ([`exe-tables-by-build.md`](exe-tables-by-build.md), [`exe-import-engine.md`](exe-import-engine.md)) | the overlays' data the port compiled into `BOF3.exe`, per held build |
| Disc section -> DAT chunk | `recipes/pc-zh.toml` and the importer's recipe rows ([`DAT_CONTAINER.md`](DAT_CONTAINER.md)) | the sections the PC kept: scripts, text, enemy tables, images, sound |
| DAT chunk -> memory | kind 0 lands at `0x803580 + tag` ([`asset-loading-path.md`](asset-loading-path.md)) | the arena |
| PC address -> name, type, count | `symbols.toml`: 3,266 `[[data]]` rows | named tables; many evidence lines name a reader in prose |
| Name -> fields, widths, ranges | the table files' field lists (`tools/tables.py`, 125 fields) | the catalogued tables only |
| PC address -> the instructions that name it | `analysis/pc_xref.json` (7,601 addresses; site, function start, instruction; a local file, not tracked) | absolute references in `.text`. Not a pointer passed on |
| Our source -> the data it touches | `analysis/data_census.tsv` (`tools/data_census.py`): every raw data access in `src/` and every `at::k` constant | taken-over code |
| PC function -> PlayStation twin | `symbols.toml` `psx` / `psx_overlay`, and the US function map (`--twins`) | paired functions |
| A patched disc's edits -> all of the above, once | `tools/disc_patch_census.py` | one patch at a time, the forward direction only |
| Reads at run time | `BOF3X_GAPWATCH` page guards ([`install-gap-reads.md`](install-gap-reads.md)) | the gap ranges of a disc-built image; the instruction that read |

What no file holds: the join. And three kinds of access no static file sees:
a table reached through a pointer handed on (`Fish_Kinds` through
`Sprite_Current`), a number that is an immediate in code on one platform and
a table on the other (the fishing ranks), and a kept chunk read at an arena
address computed at run time.

## 2. Code audits (no new tool)

Each is independent, reads code and data we hold, starts no game, and ends in
a list in `docs/`. In rough order of value for mods.

| | Audit | Asks | Result |
|---|---|---|---|
| A1 | **Set sizes** | For each of the editor's set limits (items 91, weapons 82, armour 67, accessories 51, abilities 226, resistances 0..7, faerie traits 0..5, a drop's category 0..3, lures 0..9), what do our tables and their readers say the size is | a `range` row for each field a table file holds, cited to the reader's line; a note where the editor is wrong |
| A2 | **Width and sign** | For each table the editor writes and we name, does its box's width and sign equal our `ctype` and our reader's load (`movsx` / `movzx`, a byte or a word) | a list of disagreements; each is his fault or ours |
| A3 | **Unbounded indexes** | For each table a mod can write (the table files, the kept chunks a `disc-patch` mod carries): which readers bound their index by code, which by another table's data, which not at all | the list [`rest_1g.md`](rest_1g.md) 7 is for fishing, for every moddable table: a `range` row, or the abort that is already there, by name |
| A4 | **Numbers in code** | For each editor area the census classes as code (heal amounts, random battle steps, battles counted, the clock and lock-out timers, the casino number game, the fishing ranks): every PC function and immediate that holds the number, and every second copy (the field menu's heal amounts beside the battle's, fault 10) | the candidate list for a number a mod can set (section 8 of the editor note: the missing part) |
| A5 | **Copies** | For each table a disc holds more than once (three fishing areas, 42 battle overlays, the text in `FIRST` and `AFLDKWA`): are the copies equal on every held disc, and which one does `exe_tables.py` read | a table of copy counts, and the rule a mod builder needs when a hack changes one copy only |
| A6 | **A number held twice** | Numbers that are both a table and a text (the master bonuses and system messages `0x100`..`0x110`; an item's power and its description) | the list a table mod must also change, per language layer |

A1, A2 and A6 are a day's reading each. A3 and A4 are larger and split by
module (battle, field, menu, community), one reader a group. A5 is a script
over the discs.

**What they give without the map:** range rows that turn an abort in play
into a refusal at build; the list of numbers to make settable; the input
ranges a fuzz must cover for a moddable table.

## 3. The deeper audit: the map

### 3.1 One row

A generated file, `analysis/datamap.tsv`, addresses and names only (no game
bytes, so rule 1 is not touched). One row for each (stored range, accessor):

| Column | Holds |
|---|---|
| `build`, `file`, `section`, `dest`, `offset`, `length` | the stored form on a disc: the EMI, its section, the load address, the range |
| `copies` | how many files hold the same section |
| `pc` | where it is on the PC: a `.data` address, a DAT chunk and tag, or `code` with the function |
| `symbol`, `field` | `symbols.toml`'s name; the table file's field where there is one |
| `accessor`, `site`, `rw` | the PC function, the instruction's address, read or write |
| `how` | how the accessor was found: `abs` (an absolute reference), `src` (our source's typed access), `arg` (through a pointer, by reading), `watch` (seen at run time), `twin` (the PlayStation twin's reference, carried over) |
| `psx_fn` | the accessor's PlayStation twin, where paired |

`how` is the evidence rule in a column: a row says how sure it is.

### 3.2 Both directions

`tools/datamap.py`, three questions:

- **Forward, stored to usage:** `where psx-us WORLD00/AREA030.EMI 4 0x801E2ADA`
  gives the table, the field, and every function that touches it.
  A patched disc's census becomes: each edit, and the functions it changes
  the input of.
- **Backward, usage to stored:** `of Fish_Hooked` gives every table and field
  the function touches, and for each, where it is stored on each held build
  (file, section, offset), or that no disc holds it.
- **By name:** `table Fish_Kinds` gives both.

### 3.3 Stages

| Stage | What | Done when |
|---|---|---|
| D1 | **The static join.** `exe_maps` and the place recipes, `symbols.toml`, `pc_xref.json` (made again, and made a generated file with a check), `data_census.tsv`, the twin columns. No reading, no game | every named `[[data]]` row has its stored form on each build or the word `none`, and its `abs` and `src` accessors; the tool answers the three questions; the coverage is counted: tables with no accessor found, accessors with no stored form |
| D2 | **Fields.** For the catalogued tables, an accessor's instruction offset against the field list: which field each site reads | the table files' 125 fields each have their readers, or are listed as read by no absolute site |
| D3 | **Pointers handed on.** The tables D1 counts with no accessor, or with fewer than their evidence lines name: read by a person, one module a group, rows added as `arg` with the line cited | D1's no-accessor list is empty or each entry says why |
| D4 | **Kept chunks.** The arena side: which functions read a kind-0 chunk's bytes (enemy tables, scripts, the area's own tables). Static where the tag is an immediate; the rest by D5 | each recipe row of a kept chunk has its readers or `watch` pending |
| D5 | **Run time.** The gap watch made general: guard a chosen table for a route, the spell sweep or the boss sweep, and log the reading function. Fills `watch` rows and checks the static ones | the routes' readers of each watched table are a subset of the map's, or the difference is a finding |
| D6 | **Code numbers.** A4's list as rows of kind `code`: the immediate, its function, its twin's instruction on the disc (`exe_imm.py` finds the shape) | each editor code area maps both ways |

D1 and D2 are tools and can run in one round. D3 and D4 are reading rounds
in groups. D5 needs the machine and a game. D6 follows A4.

### 3.4 What it is for

- **Mods:** the build report can name what a not-carried edit feeds, not only
  count it; a `range` row can cite every reader; the settable-number list has
  both ends.
- **Fuzz:** the inputs of a function, as tables and fields, with the ranges
  the stored form allows.
- **The disc-only install:** a gap range's readers in one query
  ([`install-gap-reads.md`](install-gap-reads.md) did this by watch, a range
  at a time).
- **Other tools:** the save editor's field list and the editor's author both
  ask "what reads this byte".
- **Take-overs:** the tables a function about to be taken over touches, and
  whether each is typed.

## 4. For the owner

1. **Grain.** A row for each table, each field, or each byte range a reader
   uses. Proposed: the table in D1, the field in D2, no finer.
2. **Where it lives.** `analysis/datamap.tsv` generated and tracked with a
   `--check`, as `data_census.tsv` is; or built on demand and not tracked.
   Proposed: tracked, since a diff of it is a review of a take-over.
3. **Which builds.** Every held build, or `psx-us` and `psx-jp` first.
   Proposed: those two first; the editor's users are on the US disc and the
   twins are the JP's.
4. **Order.** The audits first (they pay at once and A4 feeds D6), or D1
   first (it makes A2, A3 and A5 quicker). Proposed: A1 and D1 together, then
   the rest of section 2 with the map in hand.

## 5. Not in this

- A number a mod can set in place of an immediate: its own design
  ([`rom-editor-v21.md`](rom-editor-v21.md) 8). A4 and D6 give it its list.
- Any game change. Nothing here needs a ledger entry.
- The PlayStation side's own readers beyond the paired twins.
