package app

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
	"math"
	"strconv"
	"strings"
)

func shopFields(n *game.NPC) [57]int32 {
	var fields [57]int32
	for i := range fields {
		fields[i] = -1
	}
	n.Definition.Arguments(fields[:])
	return fields
}

func shopPrice(base, rate int32) int32 {
	price := int64(base) * int64(rate) / 100
	if base < 0 || rate < 0 || price > math.MaxInt32 {
		return -1
	}
	return int32(price)
}

func sellQuote(i *character.Item, args [57]int32) (int32, int32) {
	f := &i.Fields
	price := shopPrice(f[2], args[1])
	if f[63] == 0 {
		price = 1
	}
	if f[2] < 0 || args[1] < 0 || price < 0 {
		return -1, 0
	}
	kind := f[3]
	if kind == 55 {
		kind = 17
	}
	if f[56] == 0 || f[13] != f[65] || kind < 0 || kind > 47 || args[9+kind] == 0 {
		return price, 0
	}
	if f[10] > 1 && f[66] > 0 {
		return price, f[9] / f[66]
	}
	if f[10] == 1 || f[10] > 1 && f[9] == f[10] {
		return price, 1
	}
	return price, 0
}

func shopNumber(value int32, omit bool) string {
	if omit {
		return ""
	}
	return strconv.Itoa(int(value))
}

func (s *server) shopList(p *link, v *player, n *game.NPC, buy bool, now int32) string {
	args := shopFields(n)
	view := inventoryView{s.cfg, &v.login, now}
	var b strings.Builder
	fmt.Fprintf(&b, "%d|%d|%s|", p.entry.ShopSerial(), n.State.BaseImageNumber, n.State.Name)
	start, end, kind, seq := 7, 8, int32(7), int32(334)
	if buy {
		start, end, kind, seq = 4, 7, 6, 335
	}
	for _, id := range args[start:end] {
		msg, ok := s.cfg.data.Messages[id]
		if id < 0 || !ok {
			return ""
		}
		b.WriteString(msg + "|")
	}
	var products []int
	if buy {
		products = make([]int, 0, len(n.Stock))
		for j := range n.Stock {
			item := s.world.Product(n, j)
			if item == nil {
				continue
			}
			products = append(products, j)
			f := &item.Fields
			allowed, stack := 0, f[10]
			if stack == -1 {
				stack = 1
			}
			if f[3] >= 23 || item.Usable(&v.login, nil, s.cfg.data.Skills) {
				allowed = 1
			}
			price := shopPrice(f[2], args[0])
			fmt.Fprintf(&b, "%s|%s|%s|%s|%d|%d|", prepared(item.Text[1], 63), shopNumber(f[1], f[1] == -1),
				shopNumber(price, price < 0), prepared(view.effects(item, true), 1023), allowed, stack)
		}
	} else {
		for wire := 8; wire < 28; wire++ {
			slot := wire + v.inventoryPage*20
			if slot >= min(len(v.login.Items), int(v.login.State.ItemLimit)) {
				break
			}
			item := v.login.Items[slot]
			if item == nil {
				continue
			}
			f := &item.Fields
			price, available := sellQuote(item, args)
			name, image, effects := item.Text[0], item.DisplayImage(), ""
			if f[63] != 0 {
				name, image, effects = item.Text[1], f[1], view.effects(item, true)
			}
			qty, unit, flags := f[9], f[66], 0
			if f[10] < 2 {
				qty = 1
			}
			if unit <= 0 {
				unit = f[10]
			}
			if f[4]&1 != 0 {
				flags = 256
			} else if f[4]&2 != 0 {
				flags = 512
			}
			fmt.Fprintf(&b, "%s|%d|%s|%s|%d|%d|%s|%s|%d|%d|", prepared(name, 63), qty, shopNumber(image, image == -1),
				shopNumber(price, price < 0), wire, flags, prepared(item.Text[2], 63), prepared(effects, 1023), available, unit)
		}
	}
	if b.Len()+21 >= 32768 {
		return ""
	}
	out := npcWindow(p, v, n, kind, 0, seq, -1, strings.TrimSuffix(b.String(), "|"), 0, 2)
	if out != "" && buy {
		v.dialogue.products = products
	}
	return out
}
