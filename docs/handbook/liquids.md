# Liquids

[Back to the contents](index.md)

**QtCraft:** [Lava](#block-qtcraft-lava) · [Water](#block-qtcraft-water)

## QtCraft

### <a id="block-qtcraft-lava"></a>Lava

Hot liquid that glows, burns items and sets whoever touches it on fire. Next to water it turns into obsidian or cobblestone; next to flammable blocks it may start a fire.

| | |
|---|---|
| ID | `qtcraft:lava` |
| Flows | 3 blocks |
| Flow step every | 1.5 s |
| Two sources make a new one | no |
| Swimming speed | 45 % |
| Bucket | [Lava bucket](items.md#item-qtcraft-lava_bucket) |
| Water nearby | [Obsidian](blocks.md#block-qtcraft-obsidian) (source), [Cobblestone](blocks.md#block-qtcraft-cobblestone) (flowing) |
| Light | 15 of 15 |
| Light blocked | 2 of 15 |
| Solid | no |
| Replaced when building into it | yes |
| Damage on contact | 3 health points |
| Sets bodies on fire for | 15 s |
| Lights fire next to it | 3 in 100 per block update, next to flammable blocks |
| States | falling (false, true); level (0, 1, 2, 3, 4, 5, 6, 7) |

**Found in**

[Lava lake](worldgen.md#feature-qtcraft-lava_lake) (y 8–40), [Lava pool](worldgen.md#feature-qtcraft-lava_pool) (y 12–44)

### <a id="block-qtcraft-water"></a>Water

Flows up to 7 blocks from a source; two sources make a new one. Take it with a bucket.

| | |
|---|---|
| ID | `qtcraft:water` |
| Flows | 7 blocks |
| Flow step every | 0.25 s |
| Two sources make a new one | yes |
| Bucket | [Water bucket](items.md#item-qtcraft-water_bucket) |
| Light blocked | 2 of 15 |
| Solid | no |
| Replaced when building into it | yes |
| States | falling (false, true); level (0, 1, 2, 3, 4, 5, 6, 7) |

**Creatures appearing on it**

[Axolotl](creatures.md#mob-qtcraft-axolotl), [Cod](creatures.md#mob-qtcraft-cod), [Glow squid](creatures.md#mob-qtcraft-glow_squid), [Salmon](creatures.md#mob-qtcraft-salmon), [Squid](creatures.md#mob-qtcraft-squid)
