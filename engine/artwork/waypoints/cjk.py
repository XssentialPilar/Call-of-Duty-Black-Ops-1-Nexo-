"""Hand-drawn rescue lettering in the waypoint's 52 × 69 design grid."""

# Dense characters use lighter strokes to preserve the counters at HUD scale.
_STROKES = {
    "蘇": (
        (4, "M0 6H52 M14 0V12 M38 0V12 "
            "M10 13L2 25 M8 17H23L16 28 "
            "M4 28H25V50H4Z M4 39H25 M14.5 28V50 "
            "M5 55L2 67 M11 55V67 M17 55L18 67 M23 55L26 66 "
            "M50 15L29 21 M28 33H52 M40 18V69 "
            "M40 33L35 47L29 56 M40 33L45 47L50 55"),
    ),
    "生": (
        (6, "M13 2L9 16L3 27 M10 15H50 M5 40H48 M0 66H52 M28 0V66"),
    ),
    "소": (
        (7, "M26 0V8L19 24L3 37 M26 8L33 24L49 37 M26 35V65.5 M0 65.5H52"),
    ),
    "생": (
        (5, "M13 1V12L9 24L2 33 M13 12L17 24L24 32 "
            "M31 1V36 M49 0V37 M31 18H49 "
            "M21 42H31C40 42 45 47 45 54.25S40 66.5 31 66.5H21"
            "C12 66.5 7 61.5 7 54.25S12 42 21 42Z"),
    ),
    "救": (
        (4.5, "M0 14H27 M14 0V64L12 66H5 M20 2L25 9 "
              "M2 24L9 35 M2 56L14 40 M25 22L14 37 M14 39L25 53 "
              "M36 0.5L32 18L26 31 M33 16H52 "
              "M47 16L45 33L41 46L35 57L25 67 "
              "M32 22L35 38L41 53L50 67.5"),
    ),
    "援": (
        (4.5, "M0 18H17 M9 0V64L7 66H1 M1 44L17 36 "
              "M50 2.5L18 7 M20 12L24 22 M31 10L35 20 M49 8L42 23 "
              "M19 25H50 M17 36H52 M30 25L27 42L22 54L15 63 "
              "M26 45H47L42 54L35 61L24 67 M27 46L34 56L42 62L51 66.5"),
    ),
}


def glyph(letter: str) -> str:
    """Return white paths on transparency, without a font dependency."""
    return "".join(
        f'<path fill="none" stroke="#fff" stroke-width="{weight}" '
        f'stroke-linejoin="bevel" d="{path}"/>'
        for weight, path in _STROKES[letter]
    )
