# def reverse_list(xs):
#     i = 0
#     j = len(xs) - 1
#     while i < j:
#         xs[i], xs[j] = xs[j], xs[i]
#         i += 1
#         j -= 1
#     return xs


def binary_search(xs, target):
    lo = 0
    hi = len(xs) - 1
    while lo <= hi:
        mid = (lo + hi) // 2
        val = xs[mid]
        if val == target:
            return mid
        elif val < target:
            lo = mid + 1
        else:
            hi = mid - 1
    return -1

# def min_max(xs):
#     lo = xs[0]
#     hi = xs[0]
#     for x in xs:
#         if x < lo:
#             lo = x
#         if x > hi:
#             hi = x
#     return (lo, hi)


# def swap_ends(xs):
#     xs[0], xs[-1] = xs[-1], xs[0]


# def repeat_str(s, count):
#     res = ""
#     for _ in range(count):
#         res += s
#     return res


# def test_lists_and_tuples():
#     arr = [10, 20, 30, 40]
#     assert len(arr) == 4
#     assert arr[-1] == 40
#     arr.append(50)
#     assert len(arr) == 5
#     popped = arr.pop()
#     assert popped == 50
#     assert len(arr) == 4

#     reverse_list(arr)
#     assert arr == [40, 30, 20, 10]
#     swap_ends(arr)
#     assert arr == [10, 30, 20, 40]

#     sorted_arr = [2, 5, 8, 12, 16, 23, 38]
#     assert binary_search(sorted_arr, 16) == 4
#     assert binary_search(sorted_arr, 7) == -1

#     lo, hi = min_max([9, 3, 15, 1, 7])
#     assert lo == 1
#     assert hi == 15

#     empty_t = ()
#     one_t = (99,)
#     assert len(empty_t) == 0
#     assert len(one_t) == 1
#     assert one_t[0] == 99


# def test_strings():
#     s = repeat_str("ab", 3)
#     assert s == "ababab"
#     assert len(s) == 6
#     assert s[0] == "a"
#     assert s[1] == "b"
#     assert s[-1] == "b"


# test_lists_and_tuples()
# test_strings()
