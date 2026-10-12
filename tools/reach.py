"""Where can Kolobok get to? A copy of Player.cpp's movement run over a screen's collision map:
from the start points he walks and jumps (left, right, straight up) everywhere he can, every
position he passes is remembered. build_world uses it to keep coins within his reach."""
from collections import deque

WIDTH, HEIGHT = 640, 240
WALK_SPEED, JUMP_VELOCITY, GRAVITY, MAX_FALL = 1.5, -5.6, 0.4, 6.0
STEP_UP = 10
ROLL_TICKS = 28
HB_X, HB_Y, HB_W, HB_H = 6, 1, 13, 21
DAMAGE_INSET = 2
MIN_X, MAX_X = -HB_X, WIDTH - HB_X - HB_W


class Area:
    """Sums over a bitmap: is anything set inside a rectangle."""

    def __init__(self, cells):
        self.sums = [[0] * (WIDTH + 1) for _ in range(HEIGHT + 1)]
        for y in range(HEIGHT):
            row, above, out = cells[y], self.sums[y], self.sums[y + 1]
            run = 0
            for x in range(WIDTH):
                run += row[x]
                out[x + 1] = above[x + 1] + run

    def any(self, x, y, w, h):
        x0, y0 = max(0, x), max(0, y)
        x1, y1 = min(WIDTH, x + w), min(HEIGHT, y + h)
        if x0 >= x1 or y0 >= y1:
            return False
        s = self.sums
        return s[y1][x1] - s[y0][x1] - s[y1][x0] + s[y0][x0] > 0


class Walker:
    def __init__(self, solid, damage):
        self.solid, self.damage = solid, damage

    def blocked(self, x, y):
        return self.solid.any(x + HB_X, y + HB_Y, HB_W, HB_H)

    def supported(self, x, y):
        return self.solid.any(x + HB_X, y + HB_Y + HB_H, HB_W, 1)

    def dead(self, x, y):
        return y >= HEIGHT or self.damage.any(x + HB_X + DAMAGE_INSET, y + HB_Y, HB_W - 2 * DAMAGE_INSET, HB_H + 1)

    def run(self, x, y, d, jump, seen):
        """One walk step or one jump in direction d, played until Kolobok stands again (and has stopped
        rolling). Returns where he stands or None when he died."""
        vy, rem_x, rem_y = (JUMP_VELOCITY if jump else 0.0), 0.0, 0.0
        rolling, roll = jump, 0
        ticks = 0
        while True:
            ticks += 1
            if ticks > 600:
                return None
            grounded = vy >= 0 and self.supported(x, y)
            if rolling:
                roll += 1
                if grounded and roll >= ROLL_TICKS:
                    return x, y
            elif grounded and ticks > 1:
                return x, y
            rem_x += d * WALK_SPEED
            dx = int(rem_x)
            rem_x -= dx
            step = 1 if dx > 0 else -1
            for _ in range(abs(dx)):
                nx = x + step
                if nx < MIN_X or nx > MAX_X:
                    rem_x = 0
                    break
                if not self.blocked(nx, y):
                    x = nx
                    continue
                climbed = False
                if vy >= 0:
                    for up in range(1, STEP_UP + 1):
                        if self.blocked(x, y - up):
                            break
                        if not self.blocked(nx, y - up):
                            x, y, climbed = nx, y - up, True
                            break
                if not climbed:
                    rem_x = 0
                    break
            if grounded and not self.supported(x, y):
                for down in range(1, STEP_UP + 1):
                    if self.blocked(x, y + down):
                        break
                    if self.supported(x, y + down):
                        y += down
                        break
            if vy < 0:
                rem_y += vy
                dy = int(rem_y)
                rem_y -= dy
                for _ in range(-dy):
                    if self.blocked(x, y - 1):
                        vy, rem_y = 0.0, 0.0
                        break
                    y -= 1
                vy += GRAVITY
            elif self.supported(x, y):
                vy, rem_y = 0.0, 0.0
            else:
                vy = min(vy + GRAVITY, MAX_FALL)
                rem_y += vy
                dy = int(rem_y)
                rem_y -= dy
                for _ in range(dy):
                    if self.supported(x, y):
                        vy, rem_y = 0.0, 0.0
                        break
                    y += 1
            seen.add((x, y))
            if self.dead(x, y):
                return None


def reachable(solid_cells, damage_cells, starts):
    """Every hero position (x, y of Player) reachable from the start positions."""
    walker = Walker(Area(solid_cells), Area(damage_cells))
    seen = set(starts)
    stands = set()
    queue = deque()
    for x, y in starts:
        # a start point may hang in the air a little: let him drop onto the ground first
        spot = walker.run(x, y, 0, False, seen)
        if spot and spot not in stands:
            stands.add(spot)
            queue.append(spot)
    while queue:
        x, y = queue.popleft()
        for d in (-1, 1):
            for jump in (False, True):
                spot = walker.run(x, y, d, jump, seen)
                if spot and spot not in stands:
                    stands.add(spot)
                    queue.append(spot)
        spot = walker.run(x, y, 0, True, seen)
        if spot and spot not in stands:
            stands.add(spot)
            queue.append(spot)
    return seen
