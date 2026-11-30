# ISO/IEC 8632 element coverage

The catalogue was checked against Part 3 clause 8 and Annex C, Part 4
clauses 6.4.5 and 7, and the Part 1 version and placement tables with
their two corrigenda. The ranges below identify the element IDs in each
class. Encoding aliases share the same ID. For example, `INCRSYMBOL`
and `SYMBOL` share class 4, ID 27.

| Class | Family | IDs | Count |
| --- | --- | --- | ---: |
| 0 | Delimiters | 0–9, 13–23 | 21 |
| 1 | Metafile descriptor | 1–24 | 24 |
| 2 | Picture descriptor | 1–20 | 20 |
| 3 | Control | 1–12, 17–20 | 16 |
| 4 | Graphical primitives | 1–29 | 29 |
| 5 | Attributes | 1–51 | 51 |
| 6 | Escape | 1 | 1 |
| 7 | External | 1–2 | 2 |
| 8 | Segment | 1–7 | 7 |
| 9 | Application structure descriptor | 1 | 1 |

The catalogue comprises 172 binary IDs and 171 clear-text IDs. Binary
NO-OP has no Part 4 command. The clear-text alternatives include
incremental positions and the explicit end of metafile defaults.

The tests cover all catalogue IDs in metafile element lists, complete
metafiles derived from the Part 3 and Part 4 examples, and representative
version 1–4 messages in both encodings. The reference drivers are legacy
source implementations. No independent reader executable was available
for the Windows test run.

## Encoding and application boundaries

- Use binary or clear text. The legacy Character Encoding is outside
  the supported API.
- For ISO 2022 clear text, supply the designation final byte agreed for
  the selected ISO 646 repertoire. The library preserves string bytes.
- Picture and application directories preserve explicit locations. The
  reader processes the metafile sequentially.
- `ReadLimits` configures command sizes, binary partition counts,
  clear-text token counts, and the number of elements in defaults.
  `ReadError` reports the command ID and stream position when known.
- Tile data uses caller-supplied packed streams. Bitmap and run-length
  structure and alignment are checked. Fax payloads remain compressed.
- The standalone structured-record codec supports self-delimiting
  members. Bitstreams and colour lists depend on their enclosing
  element for framing.
- The library parses and writes operands. It leaves graphical rendering,
  external resource lookup, and vendor-specific interpretation to the
  application. The catalogue check does not certify a CGM profile.

## Gaps found in the audit

The application structure codec restores the encoding context. It still
needs to distinguish picture-descriptor and picture-body segment names
for context-independent COPY SEGMENT. Tile validation checks stream
length and padding. It still needs to check component and index values
against declared limits and admit registered method-specific precisions.
