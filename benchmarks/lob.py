SEED = 42
NUM_EVENTS = 20000


# --- Custom SFC32 PRNG (32-bit unsigned arithmetic, int64-safe) ---

class SFC32:
    def __init__(self, seed):
        mask = 4294967295
        self.a = seed & mask
        self.b = (seed >> 32) & mask
        self.c = 2654435769
        self.counter = 1
        for _ in range(12):
            self.next_u32()

    def next_u32(self):
        mask = 4294967295
        t = (self.a + self.b + self.counter) & mask
        self.counter = (self.counter + 1) & mask
        self.a = self.b ^ (self.b >> 9)
        self.b = (self.c + (self.c << 3)) & mask
        self.c = (((self.c << 21) | (self.c >> 11)) + t) & mask
        return t

    def rand_int(self, lo, hi):
        # Uniform-ish integer in [lo, hi)
        return lo + (self.next_u32() % (hi - lo))


# --- Custom binary min-heap (pure Python heapq) ---

def heappush(heap, item):
    heap.append(item)
    idx = len(heap) - 1
    while idx > 0:
        parent = (idx - 1) // 2
        if heap[idx] < heap[parent]:
            tmp = heap[parent]
            heap[parent] = heap[idx]
            heap[idx] = tmp
            idx = parent
        else:
            break


def heappop(heap):
    top = heap[0]
    last = heap.pop()
    n = len(heap)
    if n > 0:
        heap[0] = last
        idx = 0
        while True:
            left = 2 * idx + 1
            if left >= n:
                break
            right = left + 1
            smallest = left
            if right < n and heap[right] < heap[left]:
                smallest = right
            if heap[smallest] < heap[idx]:
                tmp = heap[idx]
                heap[idx] = heap[smallest]
                heap[smallest] = tmp
                idx = smallest
            else:
                break
    return top


# --- Limit Order Book ---

class Order:
    def __init__(self, order_id, side, price, qty):
        self.order_id = order_id
        self.side = side        # 0 = bid, 1 = ask
        self.price = price
        self.qty = qty
        self.prev = None
        self.next = None
        self.active = True
        self.in_book = False


class PriceLevel:
    def __init__(self, price):
        self.price = price
        self.head = None
        self.tail = None
        self.total_qty = 0
        self.count = 0

    def append(self, order):
        order.prev = self.tail
        order.next = None
        if self.tail is not None:
            self.tail.next = order
        else:
            self.head = order
        self.tail = order
        order.in_book = True
        self.total_qty += order.qty
        self.count += 1

    def unlink(self, order):
        if not order.in_book:
            return
        if order.prev is not None:
            order.prev.next = order.next
        else:
            self.head = order.next
        if order.next is not None:
            order.next.prev = order.prev
        else:
            self.tail = order.prev
        order.prev = None
        order.next = None
        order.in_book = False
        self.total_qty -= order.qty
        self.count -= 1

    def is_empty(self):
        return self.head is None


class BookSide:
    # Hybrid side:
    # - Flat array of 64 ticks near anchor_price for O(1) touch access
    # - Dict + custom min-heap for deeper price levels
    #   (asks store +price in heap; bids store -price so min-heap gives max bid)
    def __init__(self, side, anchor_price, window_size):
        self.side = side  # 0 = bid, 1 = ask
        self.anchor = anchor_price
        self.window = window_size
        self.near = []
        for _ in range(window_size):
            self.near.append(None)
        self.near_nonempty = 0
        self.deep = {}
        self.deep_heap = []

    def near_index(self, price):
        if self.side == 1:
            # Ask window covers [anchor, anchor + window)
            idx = price - self.anchor
        else:
            # Bid window covers (anchor - window, anchor]
            idx = self.anchor - price
        if idx >= 0 and idx < self.window:
            return idx
        return -1

    def get_level(self, price):
        idx = self.near_index(price)
        if idx >= 0:
            return self.near[idx]
        if price in self.deep:
            return self.deep[price]
        return None

    def get_or_create_level(self, price):
        idx = self.near_index(price)
        if idx >= 0:
            lvl = self.near[idx]
            if lvl is None:
                lvl = PriceLevel(price)
                self.near[idx] = lvl
                self.near_nonempty += 1
            return lvl
        if price in self.deep:
            return self.deep[price]
        lvl = PriceLevel(price)
        self.deep[price] = lvl
        if self.side == 1:
            heap_key = price
        else:
            heap_key = -price
        heappush(self.deep_heap, heap_key)
        return lvl

    def remove_if_empty(self, price):
        idx = self.near_index(price)
        if idx >= 0:
            lvl = self.near[idx]
            if lvl is not None and lvl.is_empty():
                self.near[idx] = None
                self.near_nonempty -= 1
            return
        if price in self.deep:
            lvl = self.deep[price]
            if lvl.is_empty():
                del self.deep[price]
                # Heap entry is cleaned lazily in best_level()

    def best_level(self):
        # Scan near flat array first for best-priced non-empty level
        if self.near_nonempty > 0:
            best_near = None
            for i in range(self.window):
                lvl = self.near[i]
                if lvl is not None:
                    if lvl.is_empty():
                        self.near[i] = None
                        self.near_nonempty -= 1
                    else:
                        best_near = lvl
                        break
            # Check if deep heap has an even better price (e.g. price drifted past anchor)
            best_deep = self.peek_deep_best()
            if best_near is None:
                return best_deep
            if best_deep is None:
                return best_near
            if self.side == 1:
                if best_deep.price < best_near.price:
                    return best_deep
                return best_near
            else:
                if best_deep.price > best_near.price:
                    return best_deep
                return best_near
        return self.peek_deep_best()

    def peek_deep_best(self):
        while len(self.deep_heap) > 0:
            top_key = self.deep_heap[0]
            if self.side == 1:
                price = top_key
            else:
                price = -top_key
            if price in self.deep:
                lvl = self.deep[price]
                if not lvl.is_empty():
                    return lvl
                del self.deep[price]
            heappop(self.deep_heap)
        return None


class LimitOrderBook:
    def __init__(self, init_mid):
        self.bids = BookSide(0, init_mid, 64)
        self.asks = BookSide(1, init_mid + 1, 64)
        self.orders = {}          # order_id -> Order
        self.lazy_cancelled = []  # order_ids awaiting periodic cleanup
        self.cleanup_threshold = 256
        self.trades = 0
        self.total_volume = 0
        self.checksum = 0

    def record_trade(self, price, qty):
        self.trades += 1
        self.total_volume += qty
        self.checksum = (self.checksum * 31 + price * 17 + qty) % 1000000007

    def add_limit(self, order_id, side, price, qty):
        if side == 0:
            opp = self.asks
        else:
            opp = self.bids

        # Match aggressively against opposite side while crossing
        while qty > 0:
            best = opp.best_level()
            if best is None:
                break
            if side == 0 and best.price > price:
                break
            if side == 1 and best.price < price:
                break

            cur = best.head
            while cur is not None and qty > 0:
                nxt = cur.next
                if not cur.active:
                    # Lazy-cancelled resting order discovered on match
                    best.unlink(cur)
                    if cur.order_id in self.orders:
                        del self.orders[cur.order_id]
                    cur = nxt
                    continue

                if qty < cur.qty:
                    fill = qty
                else:
                    fill = cur.qty
                qty -= fill
                cur.qty -= fill
                best.total_qty -= fill
                self.record_trade(best.price, fill)

                if cur.qty == 0:
                    cur.active = False
                    best.unlink(cur)
                    if cur.order_id in self.orders:
                        del self.orders[cur.order_id]
                cur = nxt

            if best.is_empty():
                opp.remove_if_empty(best.price)

        # Rest remaining quantity on our own side
        if qty > 0:
            if side == 0:
                own = self.bids
            else:
                own = self.asks
            order = Order(order_id, side, price, qty)
            lvl = own.get_or_create_level(price)
            lvl.append(order)
            self.orders[order_id] = order

    def cancel(self, order_id):
        if order_id not in self.orders:
            return False
        order = self.orders[order_id]
        if not order.active:
            return False
        order.active = False
        self.lazy_cancelled.append(order_id)
        if len(self.lazy_cancelled) >= self.cleanup_threshold:
            self.cleanup_cancelled()
        return True

    def reduce_qty(self, order_id, delta):
        if order_id not in self.orders:
            return False
        order = self.orders[order_id]
        if not order.active:
            return False
        if delta >= order.qty:
            return self.cancel(order_id)
        if order.side == 0:
            own = self.bids
        else:
            own = self.asks
        lvl = own.get_level(order.price)
        order.qty -= delta
        if lvl is not None:
            lvl.total_qty -= delta
        return True

    def cleanup_cancelled(self):
        for oid in self.lazy_cancelled:
            if oid in self.orders:
                order = self.orders[oid]
                if not order.active:
                    if order.in_book:
                        if order.side == 0:
                            own = self.bids
                        else:
                            own = self.asks
                        lvl = own.get_level(order.price)
                        if lvl is not None:
                            lvl.unlink(order)
                            if lvl.is_empty():
                                own.remove_if_empty(order.price)
                    del self.orders[oid]
        self.lazy_cancelled = []

    def best_bid_price(self):
        lvl = self.bids.best_level()
        if lvl is None:
            return -1
        return lvl.price

    def best_ask_price(self):
        lvl = self.asks.best_level()
        if lvl is None:
            return -1
        return lvl.price


def run_benchmark(seed, num_events):
    rng = SFC32(seed)
    mid = 10000
    book = LimitOrderBook(mid)
    next_id = 1
    recent_ids = []

    for i in range(num_events):
        action = rng.rand_int(0, 100)

        if action < 55 or len(recent_ids) == 0:
            # Passive or near-touch limit order (80% in flat window, 20% deep heap)
            side = rng.rand_int(0, 2)
            if rng.rand_int(0, 100) < 80:
                offset = rng.rand_int(0, 48)
            else:
                offset = rng.rand_int(64, 300)
            if side == 0:
                price = mid - offset
            else:
                price = mid + 1 + offset
            qty = rng.rand_int(1, 50)
            book.add_limit(next_id, side, price, qty)
            if next_id in book.orders:
                recent_ids.append(next_id)
            next_id += 1

        elif action < 85:
            # Lazy cancel a recent order
            pick = rng.rand_int(0, len(recent_ids))
            oid = recent_ids[pick]
            book.cancel(oid)
            # Swap-pop from recent_ids to keep it O(1)
            last_id = recent_ids.pop()
            if pick < len(recent_ids):
                recent_ids[pick] = last_id

        elif action < 95:
            # Aggressive crossing order
            side = rng.rand_int(0, 2)
            bb = book.best_bid_price()
            ba = book.best_ask_price()
            if side == 0:
                if ba >= 0:
                    base = ba
                else:
                    base = mid + 1
                price = base + rng.rand_int(0, 8)
            else:
                if bb >= 0:
                    base = bb
                else:
                    base = mid
                price = base - rng.rand_int(0, 8)
            qty = rng.rand_int(5, 80)
            book.add_limit(next_id, side, price, qty)
            if next_id in book.orders:
                recent_ids.append(next_id)
            next_id += 1

        else:
            # In-place qty reduction
            pick = rng.rand_int(0, len(recent_ids))
            oid = recent_ids[pick]
            delta = rng.rand_int(1, 15)
            book.reduce_qty(oid, delta)

        # Gently drift mid toward live touch every 128 events
        if (i & 127) == 0:
            bb = book.best_bid_price()
            ba = book.best_ask_price()
            if bb >= 0 and ba >= 0:
                assert bb < ba
                mid = (bb + ba) // 2

    # Final cleanup & book invariants
    book.cleanup_cancelled()
    bb = book.best_bid_price()
    ba = book.best_ask_price()
    if bb >= 0 and ba >= 0:
        assert bb < ba

    resting_qty = 0
    for oid in book.orders:
        order = book.orders[oid]
        assert order.active
        assert order.in_book
        assert order.qty > 0
        resting_qty += order.qty

    print("LOB_RESULT", seed, book.trades, book.total_volume, book.checksum, len(book.orders), resting_qty, bb, ba)


run_benchmark(SEED, NUM_EVENTS)
