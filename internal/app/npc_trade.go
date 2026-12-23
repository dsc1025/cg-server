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

func (s *server) shopBuy(v *player, n *game.NPC, products []int, text string, now int32) (string, string) {
	l := &v.login
	limit := min(len(l.Items), int(l.State.ItemLimit))
	rate := shopFields(n)[0]
	if limit <= 8 || rate < 0 || l.State.Gold < 0 {
		return "", "无法购买，请检查背包和金币。"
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
		cost  int32
		last  bool
	}
	var orders []purchase
	gold := int64(l.State.Gold)
	for {
		row, qty, tail, more, ok := shopPair(text)
		if !ok || row >= len(products) {
			return "", "购买数量或商品编号无效。"
		}
		index := products[row]
		item := s.world.Product(n, index)
		if item == nil || item.Fields[2] < 0 {
			return "", "商品已下架或缺货。"
		}
		price := int64(shopPrice(item.Fields[2], rate))
		if price < 0 {
			return "", "商品价格超出限制。"
		}
		stack := max(1, item.Fields[10])
		if int(1+(qty-1)/stack) > free-len(orders) {
			return "", "背包空间不足。"
		}
		if price > min(gold, int64(s.goldLimit()))/int64(qty) {
			return "", "金币不足或金额超出限制。"
		}
		gold -= price * int64(qty)
		for qty > 0 {
			q := min(qty, stack)
			orders = append(orders, purchase{index, q, int32(price * int64(q)), qty == q})
			qty -= q
		}
		if !more {
			break
		}
		text = tail
	}
	var out, reason string
	view := inventoryView{s.cfg, l, now}
	factory := game.NPCFactory{Config: s.cfg.primary, Roll: s.itemRoll}
	for i := 0; i < len(orders); i++ {
		order := orders[i]
		slot := freeInventory(l, v.inventoryPage)
		if !s.world.TakeProduct(n, order.index, order.qty, v.presence, l, slot, now, factory) {
			reason = "商品交付失败，请重新选择。"
			break
		}
		l.State.Gold -= order.cost
		out += view.slots(v.inventoryPage, slot)
		// A failed refill skips only the remaining stacks in this request pair.
		if !order.last && s.world.Product(n, order.index) == nil {
			reason = "库存不足，未交付的商品未扣款。"
			for !orders[i].last {
				i++
			}
		}
	}
	if out != "" {
		out = maskedNumbers("aPc", -0x78000000, l.State.Gold) + out
	}
	return out, reason
}

func (s *server) shopSell(v *player, n *game.NPC, text string, now int32) (string, string) {
	l := &v.login
	args := shopFields(n)
	var out, reason string
	for {
		reason = "出售栏位或数量无效。"
		wire, qty, tail, more, ok := shopPair(text)
		slot := wire + v.inventoryPage*20
		if !ok || wire < 8 || wire >= 28 || slot < 8 || slot >= min(len(l.Items), int(l.State.ItemLimit)) {
			break
		}
		item := l.Items[slot]
		if item == nil || item.Fields[2] < 0 || args[1] < 0 {
			reason = "物品不存在或不可出售。"
			break
		}
		price, available := sellQuote(item, args)
		if price < 0 || qty > available {
			reason = "商店不收购该物品或数量不足。"
			break
		}
		proceeds := int64(price) * int64(qty)
		if item.Fields[63] == 0 {
			proceeds = 1
		}
		if proceeds > int64(s.goldLimit())-int64(l.State.Gold) {
			reason = "出售后金币将超出携带上限。"
			break
		}
		if !s.world.EditAssets(v.presence, l, func(l *character.Login) bool {
			l.State.Gold += int32(proceeds)
			f := &item.Fields
			remaining := f[9] - f[66]*qty
			if f[10] < 2 || f[66] <= 0 || remaining < 1 {
				l.Items[slot] = nil
			} else {
				f[9] = remaining
			}
			return true
		}) {
			reason = "出售失败，请重新选择。"
			break
		}
		out += (inventoryView{s.cfg, l, now}).slots(v.inventoryPage, slot)
		if !more {
			reason = ""
			break
		}
		text = tail
	}
	if out != "" {
		out += maskedNumbers("aPc", -0x78000000, l.State.Gold)
	}
	return out, reason
}
