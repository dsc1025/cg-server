package app

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
	"strconv"
	"strings"
)

func shopPair(text string) (int, int32, string, bool, bool) {
	first, rest, ok := strings.Cut(text, "|")
	if !ok {
		return 0, 0, "", false, false
	}
	second, tail, more := strings.Cut(rest, "|")
	slot, e1 := strconv.ParseUint(strings.TrimPrefix(first, "+"), 10, 31)
	qty, e2 := strconv.ParseUint(strings.TrimPrefix(second, "+"), 10, 31)
	return int(slot), int32(qty), tail, more, e1 == nil && e2 == nil && qty > 0
}

func (s *server) shopBuy(v *player, n *game.NPC, text string, now int32) string {
	l := &v.login
	limit := min(len(l.Items), int(l.State.ItemLimit))
	rate := shopFields(n)[0]
	if limit <= 8 || rate < 0 || l.State.Gold < 0 {
		return ""
	}
	free := 0
	for _, i := range l.Items[8:limit] {
		if i == nil {
			free++
		}
	}
	type purchase struct {
		index int
		qty   int32
		last  bool
	}
	var orders []purchase
	gold := int64(l.State.Gold)
	for {
		index, qty, tail, more, ok := shopPair(text)
		item := s.world.Product(n, index)
		if !ok || item == nil || item.Fields[2] < 0 {
			return ""
		}
		price := int64(item.Fields[2]) * int64(rate) / 100
		stack := max(1, item.Fields[10])
		if int(1+(qty-1)/stack) > free-len(orders) || price > min(gold, int64(s.goldLimit()))/int64(qty) {
			return ""
		}
		gold -= price * int64(qty)
		for qty > 0 {
			q := min(qty, stack)
			orders = append(orders, purchase{index, q, qty == q})
			qty -= q
		}
		if !more {
			break
		}
		text = tail
	}
	l.State.Gold = int32(gold)
	out := maskedNumbers("aPc", -0x78000000, l.State.Gold)
	view := inventoryView{s.cfg, l, now}
	factory := game.NPCFactory{Config: s.cfg.primary, Roll: s.itemRoll}
	for i := 0; i < len(orders); i++ {
		order := orders[i]
		slot := freeInventory(l, v.inventoryPage)
		if !s.world.TakeProduct(n, order.index, order.qty, v.presence, l, slot, now, factory) {
			break
		}
		out += view.slots(v.inventoryPage, slot)
		// A failed refill skips only the remaining stacks in this request pair.
		if s.world.Product(n, order.index) == nil {
			for !orders[i].last {
				i++
			}
		}
	}
	return out
}

func (s *server) shopSell(v *player, n *game.NPC, text string, now int32) string {
	l := &v.login
	args := shopFields(n)
	gold := int64(l.State.Gold)
	out := ""
	for {
		wire, qty, tail, more, ok := shopPair(text)
		slot := wire + v.inventoryPage*20
		if !ok || wire < 8 || wire >= 28 || slot < 8 || slot >= min(len(l.Items), int(l.State.ItemLimit)) {
			return out
		}
		item := l.Items[slot]
		if item == nil || item.Fields[2] == -1 {
			return out
		}
		price, available := sellQuote(item, args)
		if qty > available {
			return out
		}
		proceeds := price * qty
		if item.Fields[63] == 0 {
			proceeds = 1
		}
		if !s.world.EditAssets(v.presence, l, func(l *character.Login) bool {
			f := &item.Fields
			remaining := f[9] - f[66]*qty
			if f[10] < 2 || f[66] <= 0 || remaining < 1 {
				l.Items[slot] = nil
			} else {
				f[9] = remaining
			}
			return true
		}) {
			return out
		}
		gold += int64(proceeds)
		out += (inventoryView{s.cfg, l, now}).slots(v.inventoryPage, slot)
		if !more {
			break
		}
		text = tail
	}
	l.State.Gold = int32(max(0, min(gold, int64(s.goldLimit()))))
	return out + maskedNumbers("aPc", -0x78000000, l.State.Gold)
}
