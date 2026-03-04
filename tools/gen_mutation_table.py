#!/usr/bin/env python3
"""
Generate the sBreedingMutationTable for daycare.c.

Produces all valid breeding permutations of base Hoenn Dex Pokémon
using Gen 9 egg groups. For gendered species, the mother's species
is used as the mutatedSpecies. For genderless species, unique pairs
(order doesn't matter) are generated with the first listed species
as the "mother" and mutatedSpecies.

Output: C code ready to paste into daycare.c
"""

# Egg group constants matching include/constants/pokemon.h
EGG_NONE         = 0
EGG_MONSTER      = 1
EGG_WATER_1      = 2
EGG_BUG          = 3
EGG_FLYING       = 4
EGG_FIELD        = 5
EGG_FAIRY        = 6
EGG_GRASS        = 7
EGG_HUMAN_LIKE   = 8
EGG_WATER_3      = 9
EGG_MINERAL      = 10
EGG_AMORPHOUS    = 11
EGG_WATER_2      = 12
EGG_DITTO        = 13
EGG_DRAGON       = 14
EGG_UNDISCOVERED = 15

# Hoenn Dex base breedable species
# Format: (hoenn_dex_num, species_name, [egg_groups], is_genderless)
# Only base (unevolved) forms that can breed.
# Baby Pokémon (Azurill, Igglybuff, Pichu, Wynaut, Budew, Chingling)
# are skipped; their adult breedable form is used instead.
# Legendaries/mythicals are excluded.
# Shedinja is excluded (cannot breed).

HOENN_BASE_SPECIES = [
    # Starters
    (1,   "SPECIES_TREECKO",     [EGG_MONSTER, EGG_DRAGON],     False),
    (4,   "SPECIES_TORCHIC",     [EGG_FIELD],                   False),
    (7,   "SPECIES_MUDKIP",      [EGG_MONSTER, EGG_WATER_1],    False),

    # Route 101-103 area
    (10,  "SPECIES_POOCHYENA",   [EGG_FIELD],                   False),
    (12,  "SPECIES_ZIGZAGOON",   [EGG_FIELD],                   False),
    (15,  "SPECIES_WURMPLE",     [EGG_BUG],                     False),

    # Water/Grass routes
    (20,  "SPECIES_LOTAD",       [EGG_WATER_1, EGG_GRASS],      False),
    (23,  "SPECIES_SEEDOT",      [EGG_FIELD, EGG_GRASS],        False),
    (26,  "SPECIES_TAILLOW",     [EGG_FLYING],                  False),
    (28,  "SPECIES_WINGULL",     [EGG_WATER_1, EGG_FLYING],     False),

    # Psychic / Bug
    (30,  "SPECIES_RALTS",       [EGG_HUMAN_LIKE, EGG_AMORPHOUS], False),  # Gen 9
    (33,  "SPECIES_SURSKIT",     [EGG_WATER_1, EGG_BUG],        False),
    (35,  "SPECIES_SHROOMISH",   [EGG_FAIRY, EGG_GRASS],        False),
    (37,  "SPECIES_SLAKOTH",     [EGG_FIELD],                   False),
    (40,  "SPECIES_ABRA",        [EGG_HUMAN_LIKE],              False),
    (43,  "SPECIES_NINCADA",     [EGG_BUG],                     False),

    # Cave / Water
    (46,  "SPECIES_WHISMUR",     [EGG_MONSTER, EGG_FIELD],      False),
    (48,  "SPECIES_MAKUHITA",    [EGG_HUMAN_LIKE],              False),
    (50,  "SPECIES_GOLDEEN",     [EGG_WATER_2],                 False),
    (52,  "SPECIES_MAGIKARP",    [EGG_WATER_2, EGG_DRAGON],     False),
    # Azurill is baby - use Marill
    (55,  "SPECIES_MARILL",      [EGG_WATER_1, EGG_FAIRY],      False),

    # Genderless - Mineral
    (57,  "SPECIES_GEODUDE",     [EGG_MINERAL],                 False),  # Geodude has gender
    # Actually let me verify - Geodude is NOT genderless. Let me fix.

    (60,  "SPECIES_NOSEPASS",    [EGG_MINERAL],                 False),  # Has gender

    (62,  "SPECIES_SKITTY",      [EGG_FIELD, EGG_FAIRY],        False),
    (64,  "SPECIES_ZUBAT",       [EGG_FLYING],                  False),
    (67,  "SPECIES_TENTACOOL",   [EGG_WATER_3],                 False),
    (69,  "SPECIES_SABLEYE",     [EGG_HUMAN_LIKE],              False),
    (70,  "SPECIES_MAWILE",      [EGG_FIELD, EGG_FAIRY],        False),
    (71,  "SPECIES_ARON",        [EGG_MONSTER],                 False),
    (74,  "SPECIES_MACHOP",      [EGG_HUMAN_LIKE],              False),
    (77,  "SPECIES_MEDITITE",    [EGG_HUMAN_LIKE],              False),
    (79,  "SPECIES_ELECTRIKE",   [EGG_FIELD],                   False),
    (81,  "SPECIES_PLUSLE",      [EGG_FAIRY],                   False),
    (82,  "SPECIES_MINUN",       [EGG_FAIRY],                   False),

    # Genderless species
    (83,  "SPECIES_MAGNEMITE",   [EGG_MINERAL],                 True),
    (85,  "SPECIES_VOLTORB",     [EGG_MINERAL],                 True),

    (87,  "SPECIES_VOLBEAT",     [EGG_BUG, EGG_HUMAN_LIKE],    False),
    (88,  "SPECIES_ILLUMISE",    [EGG_BUG, EGG_HUMAN_LIKE],    False),
    (89,  "SPECIES_ODDISH",      [EGG_GRASS],                   False),
    (92,  "SPECIES_DODUO",       [EGG_FLYING],                  False),
    # Budew is baby - use Roselia
    (94,  "SPECIES_ROSELIA",     [EGG_FAIRY, EGG_GRASS],        False),
    (96,  "SPECIES_GULPIN",      [EGG_AMORPHOUS],               False),
    (98,  "SPECIES_CARVANHA",    [EGG_WATER_2],                 False),
    (100, "SPECIES_WAILMER",     [EGG_FIELD, EGG_WATER_2],      False),
    (102, "SPECIES_NUMEL",       [EGG_FIELD],                   False),
    (104, "SPECIES_SLUGMA",      [EGG_AMORPHOUS],               False),
    (106, "SPECIES_TORKOAL",     [EGG_FIELD],                   False),
    (107, "SPECIES_GRIMER",      [EGG_AMORPHOUS],               False),
    (109, "SPECIES_KOFFING",     [EGG_AMORPHOUS],               False),
    (111, "SPECIES_SPOINK",      [EGG_FIELD],                   False),
    (113, "SPECIES_SANDSHREW",   [EGG_FIELD],                   False),
    (115, "SPECIES_SPINDA",      [EGG_FIELD, EGG_HUMAN_LIKE],   False),
    (116, "SPECIES_SKARMORY",    [EGG_FLYING],                  False),
    (117, "SPECIES_TRAPINCH",    [EGG_BUG, EGG_DRAGON],         False),  # Gen 9: Bug/Dragon
    (120, "SPECIES_CACNEA",      [EGG_GRASS, EGG_HUMAN_LIKE],   False),
    (122, "SPECIES_SWABLU",      [EGG_FLYING, EGG_DRAGON],      False),
    (124, "SPECIES_ZANGOOSE",    [EGG_FIELD],                   False),
    (125, "SPECIES_SEVIPER",     [EGG_FIELD, EGG_DRAGON],       False),

    # Genderless
    (126, "SPECIES_LUNATONE",    [EGG_MINERAL],                 True),
    (127, "SPECIES_SOLROCK",     [EGG_MINERAL],                 True),

    (128, "SPECIES_BARBOACH",    [EGG_WATER_2],                 False),
    (130, "SPECIES_CORPHISH",    [EGG_WATER_1, EGG_WATER_3],    False),

    # Genderless
    (132, "SPECIES_BALTOY",      [EGG_MINERAL],                 True),

    (134, "SPECIES_LILEEP",      [EGG_WATER_3],                 False),  # Has gender (87.5% male)
    (136, "SPECIES_ANORITH",     [EGG_WATER_3, EGG_BUG],        False),  # Has gender (87.5% male)
    # Igglybuff is baby - use Jigglypuff
    (139, "SPECIES_JIGGLYPUFF",  [EGG_FAIRY],                   False),
    (141, "SPECIES_FEEBAS",      [EGG_WATER_1, EGG_DRAGON],     False),
    (143, "SPECIES_CASTFORM",    [EGG_FAIRY, EGG_AMORPHOUS],    False),

    # Genderless
    (144, "SPECIES_STARYU",      [EGG_WATER_3],                 True),

    (146, "SPECIES_KECLEON",     [EGG_FIELD],                   False),
    (147, "SPECIES_SHUPPET",     [EGG_AMORPHOUS],               False),
    (149, "SPECIES_DUSKULL",     [EGG_AMORPHOUS],               False),
    (152, "SPECIES_TROPIUS",     [EGG_MONSTER, EGG_GRASS],      False),
    # Chingling is baby - use Chimecho
    (154, "SPECIES_CHIMECHO",    [EGG_AMORPHOUS],               False),
    (155, "SPECIES_ABSOL",       [EGG_FIELD],                   False),
    (156, "SPECIES_VULPIX",      [EGG_FIELD],                   False),
    # Pichu is baby - use Pikachu
    (158, "SPECIES_PIKACHU",     [EGG_FIELD, EGG_FAIRY],        False),
    (160, "SPECIES_PSYDUCK",     [EGG_WATER_1, EGG_FIELD],      False),
    # Wynaut is baby - use Wobbuffet
    (163, "SPECIES_WOBBUFFET",   [EGG_AMORPHOUS],               False),  # Gen 9: Amorphous
    (165, "SPECIES_NATU",        [EGG_FLYING],                  False),
    (167, "SPECIES_GIRAFARIG",   [EGG_FIELD],                   False),
    (169, "SPECIES_PHANPY",      [EGG_FIELD],                   False),
    (171, "SPECIES_PINSIR",      [EGG_BUG],                     False),
    (172, "SPECIES_HERACROSS",   [EGG_BUG],                     False),
    (173, "SPECIES_RHYHORN",     [EGG_MONSTER, EGG_FIELD],      False),
    (175, "SPECIES_SNORUNT",     [EGG_FAIRY, EGG_MINERAL],      False),
    (178, "SPECIES_SPHEAL",      [EGG_WATER_1, EGG_FIELD],      False),
    (181, "SPECIES_CLAMPERL",    [EGG_WATER_1],                 False),
    (184, "SPECIES_RELICANTH",   [EGG_WATER_1, EGG_WATER_2],    False),
    (185, "SPECIES_CORSOLA",     [EGG_WATER_1, EGG_WATER_3],    False),
    (187, "SPECIES_CHINCHOU",    [EGG_WATER_2],                 False),
    (189, "SPECIES_LUVDISC",     [EGG_WATER_2],                 False),
    (190, "SPECIES_HORSEA",      [EGG_WATER_1, EGG_DRAGON],     False),
    (193, "SPECIES_BAGON",       [EGG_DRAGON],                  False),

    # Genderless
    (196, "SPECIES_BELDUM",      [EGG_MINERAL],                 True),
]


def shares_egg_group(groups_a, groups_b):
    """Check if two species share at least one egg group."""
    return bool(set(groups_a) & set(groups_b))


def get_species_name_short(name):
    """Strip SPECIES_ prefix for comment formatting."""
    return name.replace("SPECIES_", "")


def egg_group_name(g):
    """Return a short name for an egg group."""
    names = {
        EGG_MONSTER: "Monster", EGG_WATER_1: "Water1", EGG_BUG: "Bug",
        EGG_FLYING: "Flying", EGG_FIELD: "Field", EGG_FAIRY: "Fairy",
        EGG_GRASS: "Grass", EGG_HUMAN_LIKE: "HumanLike", EGG_WATER_3: "Water3",
        EGG_MINERAL: "Mineral", EGG_AMORPHOUS: "Amorphous",
        EGG_WATER_2: "Water2", EGG_DRAGON: "Dragon",
    }
    return names.get(g, "???")


def main():
    gendered = [(d, n, g) for d, n, g, gl in HOENN_BASE_SPECIES if not gl]
    genderless = [(d, n, g) for d, n, g, gl in HOENN_BASE_SPECIES if gl]

    lines = []
    total = 0

    # --- Gendered species: Female of each × all compatible males ---
    for i, (dex_m, name_m, groups_m) in enumerate(gendered):
        section_lines = []
        for j, (dex_f, name_f, groups_f) in enumerate(gendered):
            if i == j:
                continue  # skip same-species
            if shares_egg_group(groups_m, groups_f):
                shared = set(groups_m) & set(groups_f)
                shared_str = "/".join(egg_group_name(g) for g in sorted(shared))
                # Mother = name_m, Father = name_f, Mutated = mother species
                pad_m = name_m.ljust(24)
                pad_f = name_f.ljust(24)
                pad_mut = name_m.ljust(24)
                section_lines.append(
                    f"    {{ {pad_m}, {pad_f}, {pad_mut} }}, // {shared_str}"
                )
                total += 1

        if section_lines:
            grp_str = "/".join(egg_group_name(g) for g in groups_m)
            lines.append(f"    // --- #{dex_m} {get_species_name_short(name_m)} ({grp_str}) as Mother ---")
            lines.extend(section_lines)
            lines.append("")

    # --- Genderless species: unique pairs ---
    if genderless:
        lines.append("    // === Genderless Species Pairs (order doesn't matter) ===")
        for i in range(len(genderless)):
            for j in range(i + 1, len(genderless)):
                dex_a, name_a, groups_a = genderless[i]
                dex_b, name_b, groups_b = genderless[j]
                if shares_egg_group(groups_a, groups_b):
                    shared = set(groups_a) & set(groups_b)
                    shared_str = "/".join(egg_group_name(g) for g in sorted(shared))
                    pad_a = name_a.ljust(24)
                    pad_b = name_b.ljust(24)
                    pad_mut = name_a.ljust(24)
                    lines.append(
                        f"    {{ {pad_a}, {pad_b}, {pad_mut} }}, // {shared_str}"
                    )
                    total += 1
        lines.append("")

    # Write output
    print(f"// Total entries: {total}")
    print("static const struct {")
    print("    u16 motherBaseSpecies;   // Base egg species of the mother")
    print("    u16 fatherBaseSpecies;   // Base egg species of the father")
    print("    u16 mutatedSpecies;      // The mutated offspring species")
    print("} sBreedingMutationTable[] =")
    print("{")
    print("    // Mother,              Father,              Mutated Offspring")
    for line in lines:
        print(line)
    print("};")
    print(f"\n// Total entries: {total}", file=__import__('sys').stderr)


if __name__ == "__main__":
    main()
