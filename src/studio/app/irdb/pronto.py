def pronto_playable(pronto):
    """True when the remote's loadProntoTimings() will accept this code.

    Mirrors the firmware's checks exactly, so a command Studio sends is one
    the remote can play: learned format 0000, a 20-60kHz carrier, a non-empty
    once section of at most 1024 pairs, and enough words for both sections.
    """
    try:
        words = [int(word, 16) for word in pronto.split()]
    except ValueError:
        return False
    if len(words) < 4 or words[0] != 0 or words[1] == 0:
        return False
    if not 20000 <= 4145146 // words[1] <= 60000:
        return False
    once, repeat = words[2], words[3]
    if not 1 <= once <= 1024:
        return False
    return len(words) >= 4 + 2 * (once + repeat)
