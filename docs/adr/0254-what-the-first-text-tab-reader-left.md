# 0254. What the first text tab reader left

- Status: Accepted
- Date: 2026-12-02

## Context

The first text tablature reader (ADR-0209) left six habits of real tabs
unread: lyrics written between the staves, triplets shown only by the
spacing, a rhythm line without a written time signature, pre-bends written
`(7)b9`, techniques written against a bar line (`5h|7`), and a guitar and a
bass typed as one run of ten lines with no blank line between them. Each is
common enough on the web to make a tab open wrong. The reader must stay one
pass over the lines, and every guess must still be a warning.

## Decision

**Lyrics.** Up to three lines directly under a staff are read with the other
marks under it; one whose words could be sung (no digits, no label ending in
":", a word of two letters or more, letters at least half its marks, not only
chord names) and that starts no further left than the staff's first note is a
verse, the next such line the next verse. Each syllable goes on the last beat
with notes that starts at or before its column, and never on or before the
syllable before it, so a word written more tightly than its notes ("lit-tle"
under two notes) still takes one note per syllable. A hyphen parts and joins
the syllables of a word, an underscore after one holds it (ADR-0084's
melisma), `[words]` in brackets are comments. Beats whose notes are all tied
take none. "words under the staff read as lyrics" is said once per staff,
and syllables left without a note are dropped, said.

**Triplets.** The spacing guess (ADR-0209) counts the measure in units, the
smallest gap between two notes. When no plain grid has exactly that many
slots and a grid of triplets has (a third of a half, quarter, eighth or
sixteenth note, whose slots group in threes from the start of the measure),
the notes go on it, provided each lies inside one group or over whole
groups. Inside a group a note is a triplet (`8*3:2`, `4*3:2`); over whole
groups it is a plain value. Twelve evenly spaced notes in 4/4 are eighth
triplets; two quarters, three triplet eighths and a quarter spaced in
proportion read as such. Spacing that fits a plain grid stays plain, so no
file the first version read changes.

**A time signature from a rhythm line.** With no time signature written, the
letters of a rhythm line over a measure give its meter: what they add up to
as quarters, else eighths or sixteenths (six eighths are 3/4). It holds until
other letters add up to another meter, and staves without letters keep it.
"no time signature written: taken from the rhythm line" is said where the
meter is first taken and where it changes; "4/4 assumed" only when a measure
was read with no meter at all. A written time signature still wins, and a
rhythm line that does not fill it is still read from the spacing, said.

**Pre-bends.** A fret in round brackets followed by `b` and a higher fret,
`(7)b9`, is bent before it is struck: a pre-bend of the difference, not a
ghost note. `(7)b9r7` is a pre-bend released. `(5)` alone is still a ghost
note and `7b9` still a bend.

**Techniques across a bar line.** Each string of a staff is now read once
from its first column to its last, bar lines included, instead of measure by
measure. A technique whose mark touches a bar line carries over it: `5h|7`
and `5|h7` hammer on into the next measure, `7p|5` pulls off, `7/|9` slides
into the note after the bar line. A bend's target after the bar line, `7b|9`,
is the bent note held into the measure: the same fret tied to it, its bend
held (a pre-bend of the same height). Marks not understood and guessed bends
are still said per measure, in the order the first version said them.

**A run of more lines than a staff.** A run of nine lines or more is parted
into staves of four to eight lines: the parting whose staves' letters spell
known tunings (the presets) scores highest, then six-line staves (a guitar)
and four-line ones (a bass), and on a tie the shorter staff goes last. This
is found by dynamic programming over the run, a few comparisons of pitch
classes per line. The staves of a run sound together: the first gets what is
written over and under the run, the others its rhythm line; each goes to the
first track with its tuning that no staff of the run took (so two guitars in
standard tuning are two tracks), a new track starting where the run's first
staff starts. "N lines with no blank line between read as staves of 6 and 4
lines" is said, counted per run.

## Consequences

- Six corpus files show the six habits (`lyrics.txt`, `triplets.txt`,
  `rhythm-meter.txt`, `pre-bends.txt`, `across-bars.txt`,
  `guitar-and-bass.txt`), each with its import and render snapshots; the
  fuzz test damages them with the others. The three files of ADR-0209
  import exactly as before.
- The reader is still one pass over the lines. On a 3 MB tab of 5,000
  staves (20,000 measures, debug build) the import takes what it took; a
  verse under every staff adds 0.6 s and 28 MiB, the lyrics the song holds
  (opened from `.ghost` they take 34 MiB); a bass under every guitar written
  as runs of ten lines takes 6 % longer than the same staves apart.
- Lyrics over a staff, quintuplets and other tuplets, and a technique left
  open at the end of a line of staves (continued on the next) are not read.
