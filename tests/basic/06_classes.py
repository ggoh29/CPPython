class Counter:
    def __init__(self, start):
        self.value = start

    def inc(self, delta):
        self.value += delta
        return self.value


# class StepCounter(Counter):
#     def __init__(self, start, step):
#         self.value = start
#         self.step = step

#     def inc(self, delta):
#         self.value += delta * self.step
#         return self.value


# # Diamond inheritance to exercise C3 MRO: D -> B -> C -> A
# class A:
#     def who(self):
#         return "A"


# class B(A):
#     def who(self):
#         return "B"


# class C(A):
#     def who(self):
#         return "C"


# class D(B, C):
#     pass


# class E(C, B):
#     pass


# # Precursor 1: Doubly-linked node (like LOB price-level queue)
# class ListNode:
#     def __init__(self, val):
#         self.val = val
#         self.prev = None
#         self.next = None


# def push_front(head, node):
#     node.prev = None
#     node.next = head
#     if head is not None:
#         head.prev = node
#     return node


# def unlink(head, node):
#     if node.prev is not None:
#         node.prev.next = node.next
#     else:
#         head = node.next
#     if node.next is not None:
#         node.next.prev = node.prev
#     node.prev = None
#     node.next = None
#     return head


# # Precursor 2: Binary tree node (like Treap node)
# class BSTNode:
#     def __init__(self, key):
#         self.key = key
#         self.left = None
#         self.right = None


# def bst_insert(root, key):
#     if root is None:
#         return BSTNode(key)
#     if key < root.key:
#         root.left = bst_insert(root.left, key)
#     elif key > root.key:
#         root.right = bst_insert(root.right, key)
#     return root


# def bst_contains(root, key):
#     cur = root
#     while cur is not None:
#         if key == cur.key:
#             return True
#         elif key < cur.key:
#             cur = cur.left
#         else:
#             cur = cur.right
#     return False


c = Counter(10)
# assert c.inc(5) == 15

# sc = StepCounter(10, 3)
# assert sc.inc(5) == 25

# assert D().who() == "B"
# assert E().who() == "C"

# n1 = ListNode(1)
# n2 = ListNode(2)
# n3 = ListNode(3)
# head = None
# head = push_front(head, n1)
# head = push_front(head, n2)
# head = push_front(head, n3)
# assert head.val == 3
# head = unlink(head, n2)
# assert head.val == 3
# assert head.next.val == 1
# assert n1.prev.val == 3

# tree = None
# for k in [5, 2, 8, 1, 3, 7, 9]:
#     tree = bst_insert(tree, k)
# assert bst_contains(tree, 7) is True
# assert bst_contains(tree, 4) is False
