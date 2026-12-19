package app

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/protocol"
	"strings"
)

func wireSlot(slot int) int {
	if slot < 8 {
		return slot
	}
	return 8 + (slot-8)%20
}

func (v inventoryView) slots(page int, slots ...int) string {
	var records []string
	limit := min(len(v.login.Items), int(v.login.State.ItemLimit))
	for _, slot := range slots {
		if slot < 0 || slot >= limit {
			continue
		}
		wire := wireSlot(slot)
		if slot >= 8 {
			slot = wire + page*20
		}
		var item *character.Item
		if slot < len(v.login.Items) {
			item = v.login.Items[slot]
		}
		records = append(records, v.record(item, nil, wire))
	}
	if len(records) == 0 {
		return ""
	}
	return textPacket("rU", strings.Join(records, "|"))
}

func (v inventoryView) moved(page int, move character.InventoryMove) string {
	var out string
	if move.Message != 0 {
		out = textPacket("Zd", v.cfg.messages[move.Message])
	}
	if len(move.Exchanges) == 0 {
		out += Numbers("vWpn", -1, -1)
	}
	for _, pair := range move.Exchanges {
		a, b := pair[0], pair[1]
		if a >= 8 && b >= 8 && (a-8)/20 != (b-8)/20 {
			if (a-8)/20 == page {
				out += v.slots(page, a)
				continue
			}
			if (b-8)/20 == page {
				out += v.slots(page, b)
				continue
			}
		}
		out += Numbers("vWpn", int32(wireSlot(a)), int32(wireSlot(b)))
	}
	for _, slot := range move.Refresh {
		out += v.slots(page, slot)
	}
	return out
}

func equipmentStatus(l *character.Login) string {
	a, v := &l.State, &l.Status
	fields := []int32{a.HP, v.Values[0], a.ForcePoint, v.Values[1]}
	for _, n := range v.Attributes {
		fields = append(fields, n/100)
	}
	fields = append(fields, v.Modifiers[13:16]...)
	fields = append(fields, v.Values[2:]...)
	fields = append(fields, v.Modifiers[2])
	for _, n := range v.Elements {
		fields = append(fields, max(0, n))
	}
	return maskedNumbers("aPc", 0x7bf1ffe, fields...) + characterDetails(l)
}

func (s *server) receiveInventory(q request) (outcome, []byte) {
	p := s.links[q.entry.ID.Slot]
	v := s.observer(p)
	op := q.fields[0]
	if v == nil || p.entry != q.entry || op == "SWITMM" || op == "yi" && v.walk.battle {
		return handled, nil
	}
	n := func(i int) int { return int(protocol.Integer(protocol.Field(q.fields, i))) }
	page := v.inventoryPage
	extra := int(max(0, min(4, s.cfg.primary.Integer("extbagpage", 0))))
	view := inventoryView{s.cfg, &v.login, int32(q.now.Unix())}
	if op == "SWITM" {
		next := max(0, min(extra, n(1)))
		if next == page {
			return handled, nil
		}
		var slots [20]int
		for i := range slots {
			slots[i] = next*20 + 8 + i
		}
		v.inventoryPage = next
		return handled, []byte(view.slots(next, slots[:]...))
	}
	from, to, quantity := n(1), n(2), int32(n(3))
	srcPage, dstPage := page, page
	if op != "yi" {
		quantity = -1
		if op == "SWITMP" {
			dstPage, to = n(2), n(3)
		} else {
			srcPage, from, dstPage, to = n(1), n(2), n(3), n(4)
		}
		if srcPage < 0 || srcPage > extra || from < 0 {
			return handled, nil
		}
		dstPage = max(0, min(extra, dstPage))
		if to < 0 {
			for to = 8; to < 28; to++ {
				i := to + 20*dstPage
				if i < len(v.login.Items) && v.login.Items[i] == nil {
					break
				}
			}
			if to == 28 {
				return handled, nil
			}
		}
	}
	if from > 7 {
		from += srcPage * 20
	}
	if to > 7 || op != "yi" {
		to += dstPage * 20
	}
	return s.moveInventory(p, v, view, from, to, quantity, op != "yi")
}

func (s *server) moveInventory(p *link, v *player, view inventoryView, from, to int, quantity int32, pages bool) (outcome, []byte) {
	page := v.inventoryPage
	d := s.cfg.data
	var out, notice string
	var move character.InventoryMove
	ok := s.world.EditAssets(v.presence, &v.login, func(l *character.Login) bool {
		image, effects, riding := l.State.BaseImageNumber, l.Effects, l.RidingLevel()
		move = l.MoveInventory(from, to, quantity, d.Skills, false)
		if !move.Changed {
			return false
		}
		if err := l.Recalculate(d, s.cfg.primary); err != nil {
			return false
		}
		out = view.moved(page, move)
		if move.Equipment {
			added, removed, valid := l.UpdateTitles(&d.Growth, 1)
			if !valid {
				return false
			}
			if added+removed > 0 {
				titles, err := titlePacket(l, d)
				if err != nil {
					return false
				}
				out += s.titleChanges(removed, added) + titles
			}
		}
		if image != l.State.BaseImageNumber || effects != l.Effects {
			record, err := s.playerRecord(v)
			if err != nil {
				return false
			}
			notice = textPacket("nsY", record)
			out += notice
		}
		if riding != l.RidingLevel() {
			capacity := min(30, int(s.cfg.primary.Integer("maxtechlevel", 11)))
			if capacity < 0 {
				capacity = 11
			}
			tech, err := techPackets(l, d, capacity, p.login.kind, s.cfg.messages, 1009)
			if err != nil {
				return false
			}
			out += tech
		}
		if pages {
			out += view.slots(page, from, to)
		}
		if move.Equipment {
			out += equipmentStatus(l)
			if !v.walk.battle {
				for slot := 0; slot < 5; slot++ {
					if l.Pets[slot] == nil {
						continue
					}
					status, err := petSummary(l, slot, d, max(1, int(s.cfg.primary.Integer("maxlevel", 130))))
					if err != nil {
						return false
					}
					out += status
				}
			}
		}
		preview := p.stream
		_, err := preview.Encode([]byte(out), s.dict, false)
		return err == nil
	})
	if !ok {
		if move.Changed {
			move = character.InventoryMove{Refresh: []int{from, to}}
		}
		return handled, []byte(view.moved(page, move))
	}
	if v.walk.riding && (from == 7 || to == 7) {
		out += s.dismount(p, v)
	}
	if notice != "" {
		s.viewers(p.recipient, false, func(other *link, _ *player) {
			if other != p {
				s.sendSelection(other, []byte(notice))
			}
		})
	}
	return handled, []byte(out)
}
