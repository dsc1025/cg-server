package app

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/character"
)

func (s *server) boxCandidates(id int32, members, rank int) []int32 {
	fixed, normal, rare := 6-members, 4+members, 0
	switch id {
	case 18004:
		fixed, normal, rare = 0, 8, 2
	case 18003:
		fixed, normal, rare = 0, 8, members
	}
	var ids []int32
	for range fixed {
		s.itemRoll(0, 2)
		ids = append(ids, 18983)
	}
	for i := range normal + rare {
		category := 6
		if i < normal {
			n := s.itemRoll(1, 61)
			switch {
			case n <= 40:
				category = (n - 1) / 10
			case n == 41:
				category = 4
			case n <= 51:
				category = 5
			default:
				ids = append(ids, -1)
				continue
			}
		}
		level := max(rank, 0)
		switch n := s.itemRoll(1, 100); {
		case n >= 99:
			level += 3
		case n >= 96:
			level += 2
		case n >= 91:
			level++
		}
		item := int32(-1)
		if level > 0 && s.cfg.data.Items != nil {
			item, _ = s.cfg.data.Items.Choose(category, min(level, 30), s.itemRoll)
		}
		ids = append(ids, item)
	}
	return ids
}

func (s *server) boxSelect(ids []int32, rank int32) (int32, int32) {
	var gold int32
	pos := s.itemRoll(0, len(ids))
	for i := range ids {
		var id int32
		if pos < len(ids) {
			id = ids[pos]
		}
		if id > 0 {
			return id, 0
		}
		if id < 0 {
			bound := int(rank * 50)
			for range ids[i:] {
				n := s.itemRoll(100, 200)
				if rank != 0 {
					gold = rank*int32(n) + int32(s.itemRoll(min(0, bound), max(0, bound)))
				}
			}
			break
		}
		pos++
		if pos >= len(ids) {
			pos = 0
		}
	}
	s.itemRoll(0, 2)
	return 18983, gold
}

func (s *server) awardBox(v *player, now, rank int32, ids []int32, available *int) string {
	l := &v.login
	id, gold := s.boxSelect(ids, rank)
	slot := freeInventory(l, v.inventoryPage)
	var item *character.Item
	if slot >= 0 && *available > 0 {
		item = character.NewItem(id, now, s.cfg.data, s.cfg.primary, s.itemRoll)
	}
	if item == nil {
		gold = 1
	} else {
		*available--
	}
	if gold > 0 {
		old := l.State.Gold
		l.State.Gold = min(s.goldLimit(), old+gold)
		return textPacket("Zd", fmt.Sprintf(s.cfg.messages[839], l.State.Gold-old)) + maskedNumbers("aPc", -0x78000000, l.State.Gold)
	}
	if uint32(item.Fields[3]) < 24 {
		percent := 100
		switch n := s.itemRoll(1, 100); {
		case n <= 10:
			percent = s.itemRoll(1, 24)
		case n <= 35:
			percent = s.itemRoll(25, 49)
		case n <= 75:
			percent = s.itemRoll(50, 74)
		case n <= 90:
			percent = s.itemRoll(75, 99)
		}
		item.Fields[65] = max(1, int32(float64(item.Fields[13])*(float64(percent)*0.01)))
	}
	l.Items[slot] = item
	name := item.Text[0]
	if item.Fields[63] != 0 {
		name = item.Text[1]
	}
	view := inventoryView{s.cfg, l, now}
	return view.slots(v.inventoryPage, slot) + textPacket("Zd", fmt.Sprintf(s.cfg.messages[506], name))
}
