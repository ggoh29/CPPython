# def factorial(n):
#     res = 1
#     i = 2
#     while i <= n:
#         res *= i
#         i += 1
#     return res


def fib_iter(n):
    if n <= 1:
        return n
    a = 0
    b = 1
    for _ in range(2, n + 1):
        nxt = a + b
        a = b
        b = nxt
    return b


# def gcd(a, b):
#     while b != 0:
#         tmp = a % b
#         a = b
#         b = tmp
#     return a


# def is_prime(n):
#     if n < 2:
#         return False
#     if n == 2:
#         return True
#     if n % 2 == 0:
#         return False

#     # Comments and blank lines inside indented blocks
#     d = 3
#     while d * d <= n:
#         if n % d == 0:
#             return False
#         d += 2
#     return True


# def sum_odds_skip_multiples(limit, skip):
#     total = 0
#     for i in range(1, limit, 2):
#         if i % skip == 0:
#             continue
#         if total > 50:
#             break
#         total += i
#     return total


# def range_variants():
#     s1 = 0
#     for x in range(5):
#         s1 += x
#     assert s1 == 10

#     s2 = 0
#     for x in range(10, 0, -3):
#         s2 += x
#     # 10 + 7 + 4 + 1
#     assert s2 == 22


# assert factorial(0) == 1
# assert factorial(1) == 1
# assert factorial(6) == 720

# assert fib_iter(0) == 0
# assert fib_iter(1) == 1
assert fib_iter(10) == 55

# assert gcd(48, 18) == 6
# assert gcd(101, 10) == 1

# assert is_prime(1) is False
# assert is_prime(2) is True
# assert is_prime(29) is True
# assert is_prime(49) is False

# assert sum_odds_skip_multiples(20, 3) == 54
# range_variants()
