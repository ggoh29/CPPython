# def count_freq(xs):
#     freq = {}
#     for x in xs:
#         if x in freq:
#             freq[x] = freq[x] + 1
#         else:
#             freq[x] = 1
#     return freq


# def two_sum(nums, target):
#     seen = {}
#     for i in range(len(nums)):
#         need = target - nums[i]
#         if need in seen:
#             return (seen[need], i)
#         seen[nums[i]] = i
#     return (-1, -1)


# def dict_churn(n):
#     # Insert and delete repeatedly to exercise tombstones and table resizing
#     d = {}
#     for i in range(n):
#         d[i] = i * 10
#         if i >= 8:
#             del d[i - 8]
#     assert len(d) == 8
#     for i in range(n - 8, n):
#         assert i in d
#         assert d[i] == i * 10
#     for i in range(0, n - 8):
#         assert i not in d


# def dedup_preserve_order(xs):
#     seen = set()
#     out = []
#     for x in xs:
#         if x not in seen:
#             seen.add(x)
#             out.append(x)
#     return out


# def test_dicts_and_sets():
#     lit = {"a": 1, "b": 2}
#     assert len(lit) == 2
#     lit["a"] = 99
#     assert lit["a"] == 99
#     del lit["b"]
#     assert "b" not in lit
#     assert len(lit) == 1

#     f = count_freq(["x", "y", "x", "z", "x", "y"])
#     assert f["x"] == 3
#     assert f["y"] == 2
#     assert f["z"] == 1

#     i, j = two_sum([2, 7, 11, 15], 9)
#     assert i == 0
#     assert j == 1

#     dict_churn(128)

#     s = {1, 2, 3}
#     assert 2 in s
#     s.add(4)
#     assert len(s) == 4
#     s.remove(2)
#     assert 2 not in s
#     s.discard(999)
#     assert len(s) == 3

#     assert dedup_preserve_order([3, 1, 2, 1, 3, 4, 2]) == [3, 1, 2, 4]

f = {1,2,3}
dct = {1:2, "a":3}
# test_dicts_and_sets()
