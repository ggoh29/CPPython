def safe_div(a, b):
    try:
        return a // b
    except ZeroDivisionError:
        return -1


def safe_dict_get(d, key, default):
    try:
        return d[key]
    except KeyError:
        return default


def safe_list_get(xs, idx, default):
    try:
        return xs[idx]
    except IndexError:
        return default


def level3(flag):
    if flag:
        raise ValueError("bad value")
    return 42


def level2(flag):
    x = level3(flag)
    return x + 1


def level1(flag):
    try:
        return level2(flag)
    except ValueError:
        return -99


def catch_bare():
    try:
        raise RuntimeError("boom")
    except:
        return 123


assert safe_div(10, 2) == 5
assert safe_div(10, 0) == -1

d = {"k": 7}
assert safe_dict_get(d, "k", -1) == 7
assert safe_dict_get(d, "missing", -1) == -1

xs = [10, 20, 30]
assert safe_list_get(xs, 1, -1) == 20
assert safe_list_get(xs, 99, -1) == -1

assert level1(False) == 43
assert level1(True) == -99
assert catch_bare() == 123
