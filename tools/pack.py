import sqlite3, struct, os, sys

DB_PATH = "/home/claude/work/upload2/RoboZZle-Droid-master/assets/databases/ROBOZZLE"
OUT_DIR = "/home/claude/work/packer/out"
os.makedirs(OUT_DIR, exist_ok=True)

BANK_SIZE = 16384
FIRST_DATA_BANK = 2
MAX_TITLE_LEN = 28

def encode_grid_rle(items, colors):
    syms = []
    for i in range(192):
        it = items[i]
        if it == '#':
            syms.append(0)
        else:
            col = colors[i]
            base = {'R':1,'G':2,'B':3}[col]
            if it == '*':
                base += 3
            syms.append(base)
    out = bytearray()
    i = 0
    while i < len(syms):
        j = i
        while j < len(syms) and syms[j] == syms[i] and (j - i) < 32:
            j += 1
        run = j - i
        sym = syms[i]
        out.append(((run - 1) << 3) | sym)
        i = j
    return bytes(out)

def encode_record(row):
    (id_, title, allowed, colors, items, rcol, rrow, rdir, sublens) = row
    title_b = title.encode('ascii', errors='replace')[:MAX_TITLE_LEN]
    sub = (sublens or '').rstrip('\x00')
    funclens = []
    for i in range(5):
        if i < len(sub) and sub[i] != '\x00':
            funclens.append(int(sub[i], 16) + 1)
        else:
            funclens.append(0)
    # clamp to our engine's MAX_INSTR (10)
    funclens = [min(x, 10) for x in funclens]

    rec = bytearray()
    rec.append(len(title_b))
    rec += title_b
    rec.append(rcol)
    rec.append(rrow)
    rec.append(rdir)
    rec.append(allowed & 7)
    for f in funclens:
        rec.append(f)
    rec += encode_grid_rle(items, colors)
    return bytes(rec)

def _blank_grid():
    return [['#'] * 16 for _ in range(12)]

def original_seven_puzzles():
    """The 7 hand-authored puzzles from the very first version of this port,
    each independently verified against a reference simulator of engine_step()
    before this project had access to the real puzzle database."""
    puzzles = []

    def add(title, rcol, rrow, rdir, funclens, allowed, cells):
        items = _blank_grid()
        colors = _blank_grid()
        for (x, y, kind, color) in cells:
            items[y][x] = kind
            colors[y][x] = color
        puzzles.append(dict(
            title=title, rcol=rcol, rrow=rrow, rdir=0,
            funclens=funclens, allowed=allowed,
            items=''.join(''.join(r) for r in items),
            colors=''.join(''.join(r) for r in colors),
        ))

    # First Steps
    cells = [(x, 6, ' ', 'R') for x in range(1, 7)]
    cells[-1] = (6, 6, '*', 'R')
    add("First Steps", 1, 6, 0, [5, 0, 0, 0, 0], 0, cells)

    # Turn
    cells = [(x, 1, ' ', 'R') for x in range(1, 4)] + [(3, y, ' ', 'R') for y in range(1, 4)]
    cells = [c for c in cells if c[:2] != (3, 3)] + [(3, 3, '*', 'R')]
    add("Turn", 1, 1, 0, [5, 0, 0, 0, 0], 0, cells)

    # Keep Going
    cells = [(x, 5, ' ', 'R') for x in range(1, 10)]
    cells[-1] = (9, 5, '*', 'R')
    add("Keep Going", 1, 5, 0, [2, 0, 0, 0, 0], 0, cells)

    # Helper Function
    cells = [(x, 2, ' ', 'R') for x in range(1, 7)]
    cells[-1] = (6, 2, '*', 'R')
    add("Helper Function", 1, 2, 0, [3, 3, 0, 0, 0], 0, cells)

    # Follow the Colors
    cells = [(1, 4, ' ', 'R'), (2, 4, ' ', 'G'), (3, 4, ' ', 'R'),
             (4, 4, ' ', 'B'), (5, 4, '*', 'G')]
    add("Follow the Colors", 1, 4, 0, [5, 0, 0, 0, 0], 0, cells)

    # Painter
    cells = [(x, 3, ' ', 'B') for x in range(1, 5)]
    cells[-1] = (4, 3, '*', 'B')
    add("Painter", 1, 3, 0, [4, 0, 0, 0, 0], 1, cells)

    # Fork in the Road
    cells = [(x, 3, ' ', 'R') for x in range(1, 5)]
    cells = [c for c in cells if c[:2] != (4, 3)] + [(4, 3, ' ', 'G')]
    cells += [(4, y, ' ', 'G') for y in (4, 5)]
    cells = [c for c in cells if c[:2] != (4, 5)] + [(4, 5, '*', 'G')]
    add("Fork in the Road", 1, 3, 0, [4, 2, 0, 0, 0], 0, cells)

    return puzzles

def encode_direct(p):
    title_b = p['title'].encode('ascii', errors='replace')[:MAX_TITLE_LEN]
    rec = bytearray()
    rec.append(len(title_b))
    rec += title_b
    rec.append(p['rcol'])
    rec.append(p['rrow'])
    rec.append(p['rdir'])
    rec.append(p['allowed'] & 7)
    for f in p['funclens']:
        rec.append(f)
    rec += encode_grid_rle(p['items'], p['colors'])
    return bytes(rec)

def main():
    conn = sqlite3.connect(DB_PATH)
    c = conn.cursor()
    c.execute("""SELECT id, title, allowedCommands, colors, items, robotCol, robotRow, robotDir, subLengths
                 FROM PUZZLES
                 WHERE length(items)=192 AND length(colors)=192
                   AND robotCol BETWEEN 0 AND 15 AND robotRow BETWEEN 0 AND 11
                   AND robotDir BETWEEN 0 AND 3
                   AND title IS NOT NULL AND length(title) > 0
                 ORDER BY
                   CASE WHEN submittedBy = 'igoro' OR submittedBy = '' OR submittedBy IS NULL
                        THEN 0 ELSE 1 END,
                   difficulty ASC, id ASC""")
    rows = c.fetchall()
    print(f"candidate puzzles: {len(rows)}", file=sys.stderr)

    records = []
    skipped = 0

    for p in original_seven_puzzles():
        records.append(encode_direct(p))
    print(f"prepended {len(records)} original hand-authored puzzles", file=sys.stderr)

    for row in rows:
        items = row[4]
        # must have at least one star and a valid (non-wall) robot start cell
        if '*' not in items:
            skipped += 1
            continue
        rcol, rrow = row[5], row[6]
        if items[rrow*16+rcol] == '#':
            skipped += 1
            continue
        rec = encode_record(row)
        if len(rec) > BANK_SIZE - 4:
            skipped += 1
            continue
        records.append(rec)

    print(f"kept: {len(records)}  skipped: {skipped}", file=sys.stderr)

    # pack data records into banks, never splitting a record across a bank boundary
    data_banks = []  # list of bytearray
    index = []       # list of (bank, offset) per puzzle, in final order
    cur = bytearray()
    cur_bank_num = FIRST_DATA_BANK
    for rec in records:
        if len(cur) + len(rec) > BANK_SIZE:
            data_banks.append(cur)
            cur = bytearray()
            cur_bank_num += 1
        index.append((cur_bank_num, len(cur)))
        cur += rec
    if len(cur) > 0:
        data_banks.append(cur)

    print(f"data banks: {len(data_banks)} (banks {FIRST_DATA_BANK}..{FIRST_DATA_BANK+len(data_banks)-1})", file=sys.stderr)

    # index banks: 3 bytes/entry, don't split an entry across a bank
    entries_per_bank = (BANK_SIZE // 3)
    index_bank_start = FIRST_DATA_BANK + len(data_banks)
    index_banks = []
    cur = bytearray()
    for (b, off) in index:
        if len(cur) + 3 > entries_per_bank * 3:
            index_banks.append(cur)
            cur = bytearray()
        cur += struct.pack("<BH", b, off)
    if len(cur) > 0:
        index_banks.append(cur)

    print(f"index banks: {len(index_banks)} (banks {index_bank_start}..{index_bank_start+len(index_banks)-1})", file=sys.stderr)

    # write raw bin files
    for i, buf in enumerate(data_banks):
        bank_num = FIRST_DATA_BANK + i
        with open(f"{OUT_DIR}/bank{bank_num}.bin", "wb") as f:
            f.write(buf)
    for i, buf in enumerate(index_banks):
        bank_num = index_bank_start + i
        with open(f"{OUT_DIR}/bank{bank_num}.bin", "wb") as f:
            f.write(buf)

    total_banks = len(data_banks) + len(index_banks)
    with open(f"{OUT_DIR}/puzzle_bank_meta.h", "w") as f:
        f.write("#ifndef PUZZLE_BANK_META_H\n#define PUZZLE_BANK_META_H\n\n")
        f.write(f"#define TOTAL_PUZZLES {len(records)}\n")
        f.write(f"#define INDEX_BANK_START {index_bank_start}\n")
        f.write(f"#define INDEX_BANK_COUNT {len(index_banks)}\n")
        f.write(f"#define INDEX_ENTRIES_PER_BANK {entries_per_bank}\n")
        f.write(f"#define DATA_BANK_START {FIRST_DATA_BANK}\n")
        f.write(f"#define DATA_BANK_COUNT {len(data_banks)}\n")
        f.write(f"#define TOTAL_BANK_COUNT {total_banks}\n")
        f.write("\n#endif\n")

    with open(f"{OUT_DIR}/bank_list.txt", "w") as f:
        for i in range(len(data_banks)):
            f.write(f"{FIRST_DATA_BANK+i}\n")
        for i in range(len(index_banks)):
            f.write(f"{index_bank_start+i}\n")

    print("done", file=sys.stderr)

if __name__ == "__main__":
    main()
