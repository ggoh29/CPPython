SCALE = 10


def fib_rec(n):
    if n <= 1:
        return n
    return fib_rec(n - 1) + fib_rec(n - 2)


# def pow_fast(base, exp):
#     if exp == 0:
#         return 1
#     half = pow_fast(base, exp // 2)
#     if exp % 2 == 0:
#         return half * half
#     return half * half * base


# def maybe_double(x):
#     if x < 0:
#         return
#     return x * 2


# def inc_scaled(x):
#     # Local variable shadows reading module global only if assigned; here SCALE is read
#     return x + SCALE


# def shadow_global(SCALE):
#     return SCALE + 1


# def apply_twice(fn, val):
#     return fn(fn(val))


# def add_one(x):
#     return x + 1


# def transform_list(xs, fn):
#     out = []
#     for x in xs:
#         out.append(fn(x))
#     return out


# def transform_list_2(xs, fn):
#     out = [1,2,3]
#     for x in xs:
#         out.append(fn(x))
#     return out



assert fib_rec(0) == 0
assert fib_rec(1) == 1
assert fib_rec(8) == 21

# assert pow_fast(2, 0) == 1
# assert pow_fast(2, 10) == 1024
# assert pow_fast(3, 5) == 243

# assert maybe_double(-3) is None
# assert maybe_double(7) == 14

# assert inc_scaled(5) == 15
# assert shadow_global(100) == 101
# assert SCALE == 10

# assert apply_twice(add_one, 5) == 7
# assert transform_list([1, 2, 3], add_one) == [2,3,4]
