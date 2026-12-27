# Components

## General requirements

- Returns in [-100, 100]
- Returns 0 if irrelevant
- Returns participating pieces (enemy + own)
- Can be measured quickly
- Atomic
- Non-overlapping
- Strictly positional
- Based on principles → King, Development, Initiative, Pawns, Pieces, Space

## A. King

1. Safety
   - General amount of harassers
   - King centrality → can also be good
   - King has pawns in front of him
   - King has no (semi-)open files in [-1, 1] ranks
   - King has luft
   - King can castle
2. Pressure from an attack
   - Attacker BB
   - Defender BB
     - (Attacker BB, Defender BB: calculate Δ?)
   - Attacker distance
   - Attacker coordination
   - Pawn storm strength
3. King as a piece
   - Pawn proximity
   - Taking key squares

## B. Development

- Knights
- Bishops
- Rook connection + central
- Queen exposure

## C. Initiative

- Threats (MVV-LVA)
- Pawn harassment
- Checks?

## D. Space

- Center control / attackers to center
- Locked center
- Base control (occupied space behind our pawn chains)

## E. Pawns

- Pawn structure:
  - Pawn chains
  - Doubled (isolated) pawns
  - Isolated pawns, IQP
  - Backwards pawns
  - Pawn islands
  - (Connected) passed pawns
  - C + D pawns
  - Pressure on weaknesses (from pieces)
  - Outpost squares
- Pawn dynamics:
  - Pawn break (defended push square)
  - Pawn lever (attack on underdefended pawn)
  - Pass candidates (attackers < defenders in span)
  - Passed pawn advancement
  - Passed pawn path occupancy
  - Rooks behind passed pawns
  - Passed pawns on bad bishop's colour

## F. Knights

- Knights on outposts
- Knight mobility (also covers knights on the rim and stuck knights)

## G. Bishops

- Fianchettoed bishops
- Good bishop / bad bishops
- Bishop pair
- Bishop mobility
- Opposite colour bishops

## H. Rooks

- Connected rooks
- Rook on open file
- Rook on 7th
- Rook on semi-open file
- Lifted rook (rook on 3rd)
- Rook mobility

## I. Queen

- Nothing for queen: tactical piece, things like "don't bring out too early" are more of an "other piece moves better" thing, rather than a queen being generally bad out

## J. Geometry

- Blockade squares
- Pins
- X-ray attack
- Long diagonal
- Batteries (all of them, replaces the rook battery)

## K. Material

- Relative lead (how valuable is +2 given the abs. count?)
- Queen on board (yes/no per side, tells the network when king safety matters)
