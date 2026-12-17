def add(a, b):
    return a + b

def one(x):
    return x + 1

def two(f):
    def intermediate(x):
        return f(f(x))
    return intermediate

def three(f):
    def intermediate(x):
        return f(f(f(x)))
    return intermediate


def precedence_check():
    # Unary minus binds looser than **; ** is right-associative
    assert -2 ** 2 == -4
    assert (-2) ** 2 == 4
    assert 2 ** 3 ** 2 == 512
    assert 2 + 3 * 4 == 14
    assert (2 + 3) * 4 == 20
    assert 17 // 5 == 3
    assert 17 % 5 == 2
    assert -7 // 2 == -4
    assert -7 % 2 == 1
    assert 1.5 + 2.5 == 4.0
    assert 5 / 2 == 2.5


def clamp(x, lo, hi):
    if x < lo:
        return lo
    if x > hi:
        return hi
    return x


def _fail_if_called():
    # Dividing by zero fails immediately if short-circuiting didn't happen
    return 1 // 0


# def short_circuit_check():
#     a = False and _fail_if_called()
#     b = True or _fail_if_called()
#     assert a is False
#     assert b is True
#     assert (0 and _fail_if_called()) == 0
#     assert (42 or _fail_if_called()) == 42
#     assert (not False) is True
#     assert (not 0) is True
#     assert (not 5) is False
#     x = None
#     assert x is None
#     assert x is not 0


# def accumulate(n):
#     total = 0
#     total += n
#     total *= 3
#     total -= 4
#     total //= 2
#     return total

add(10, 25) + add(4, add(1,2))
assert add(10, 25) == 35
assert add(-5, 5) == 0
assert three(two)(one)(0) == 8
assert two(three)(one)(0) == 9
precedence_check()
# assert clamp(-10, 0, 100) == 0
# assert clamp(150, 0, 100) == 100
# assert clamp(42, 0, 100) == 42
# short_circuit_check()
# assert accumulate(6) == 7
