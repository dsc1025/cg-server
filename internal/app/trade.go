package app

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/session"
	"slices"
	"strings"
)

type offeredPet struct {
	pet       *character.Pet
	record    string
	skills    [10]int32
	equipment [5]*character.Item
	values    [5]character.Item
}

func snapshotOfferedPet(pet *character.Pet) offeredPet {
	name := pet.Text[1]
	if name == "" {
		name = pet.Text[0]
	}
	offer := offeredPet{pet: pet, record: tradePetRecord(pet, name), skills: pet.Skills, equipment: pet.Equipment}
	for i, item := range pet.Equipment {
		if item != nil {
			offer.values[i] = *item
		}
	}
	return offer
}

type tradeState struct {
	partner session.ID
	targets []session.ID
	phase   int
	offer   character.TradeOffer
	items   []*character.Item
	values  []character.Item
	pets    []offeredPet
}

func (s *server) tradeReachable(p *link, v *player, q *link, t *player) bool {
	if p == q || v.walk.battle || t.walk.battle || p.recipient.Scene != q.recipient.Scene {
		return false
	}
	if slices.Contains(s.partyIDs(p, v), q.entry.ID) {
		return true
	}
	dx, dy := q.recipient.X-p.recipient.X, q.recipient.Y-p.recipient.Y
	if dx >= -1 && dx <= 1 && dy >= -1 && dy <= 1 {
		return true
	}
	dir := v.login.State.Dir & 7
	return dx == 2*offsets[dir][0] && dy == 2*offsets[dir][1] && (dir+4)&7 == t.login.State.Dir&7
}

func (s *server) tradeTargets(p *link, v *player) string {
	v.trade.targets = nil
	var b strings.Builder
	add := func(q *link, t *player) {
		if t == nil || len(v.trade.targets) >= 10 || t.login.State.DataFlags1&0x80 == 0 || !s.tradeReachable(p, v, q, t) || slices.Contains(v.trade.targets, q.entry.ID) {
			return
		}
		v.trade.targets = append(v.trade.targets, q.entry.ID)
		b.WriteString(prepared(t.login.State.Name, 127) + "|")
	}
	for _, id := range s.partyIDs(p, v) {
		q := s.links[id.Slot]
		if t := s.observer(q); t != nil && q.entry.ID == id {
			add(q, t)
		}
	}
	c, dir := cell(p), v.login.State.Dir&7
	for range 2 {
		c.X += offsets[dir][0]
		c.Y += offsets[dir][1]
		for i, h := range s.world.Objects.At(c) {
			if i >= 20 {
				break
			}
			for _, slot := range s.slots {
				q := s.links[slot]
				if t := s.observer(q); t != nil && t.presence.Object == h {
					add(q, t)
					break
				}
			}
		}
	}
	if b.Len() == 0 {
		return textPacket("Zd", s.cfg.messages[1384])
	}
	return textPacket("Cxo", b.String())
}

func (s *server) cancelTrade(id session.ID, v *player) string {
	partner := v.trade.partner
	if partner == (session.ID{}) {
		return ""
	}
	v.trade = tradeState{}
	out := textPacket("Zd", s.cfg.messages[1385]) + Numbers("We", 0)
	q := s.links[partner.Slot]
	if t := s.observer(q); t != nil && q.entry.ID == partner && t.trade.partner == id {
		t.trade = tradeState{}
		s.sendSelection(q, []byte(out))
	}
	return out
}

func (s *server) receiveTrade(r request) (outcome, []byte) {
	p := s.links[r.entry.ID.Slot]
	v := s.observer(p)
	if v == nil || p.entry != r.entry {
		return handled, nil
	}
	index := int(protocol.Integer(protocol.Field(r.fields, 1)))
	id := v.trade.partner
	switch r.fields[0] {
	case "ixH":
		return handled, []byte(s.tradeTargets(p, v))
	case "QeuC":
		if index < 0 || index >= len(v.trade.targets) || id != (session.ID{}) {
			return handled, nil
		}
		id = v.trade.targets[index]
	case "suI":
		return handled, []byte(s.cancelTrade(r.entry.ID, v))
	case "OU":
		if index == 0 {
			return handled, []byte(s.cancelTrade(r.entry.ID, v))
		}
	}
	if id == (session.ID{}) {
		return handled, nil
	}
	q := s.links[id.Slot]
	t := s.observer(q)
	if t == nil || q.entry.ID != id || !s.tradeReachable(p, v, q, t) {
		return handled, []byte(s.cancelTrade(r.entry.ID, v))
	}
	if r.fields[0] == "QeuC" {
		if t.login.State.DataFlags1&0x80 == 0 {
			return handled, nil
		}
		if t.trade.partner != (session.ID{}) {
			return handled, []byte(textPacket("Zd", fmt.Sprintf(s.cfg.messages[1388], t.login.State.Name)) + Numbers("We", 0))
		}
		v.trade, t.trade = tradeState{partner: id}, tradeState{partner: p.entry.ID}
		a := &v.login.State
		s.sendSelection(q, []byte("ms "+protocol.Escape(prepared(a.Name, 63))+" "+protocol.Number(a.Level)+" \n"))
		return handled, nil
	}
	if t.trade.partner != r.entry.ID {
		return handled, []byte(s.cancelTrade(r.entry.ID, v))
	}
	now := int32(r.now.Unix())
	s.expireInventory(p, v, now)
	s.expireInventory(q, t, now)
	if r.fields[0] == "aiAb" {
		return s.offerTrade(r, v, q, t)
	}
	if v.trade.phase != 1 {
		return handled, nil
	}
	v.trade.phase = 2
	if t.trade.phase != 2 {
		s.sendSelection(q, []byte(Numbers("We", 1)))
		return handled, nil
	}
	return s.commitTrade(p, v, q, t, now)
}

func tradeInteger(field string, capacity int) int {
	field = strings.TrimLeft(field[:min(len(field), capacity-1)], " \t\r\n\v\f")
	negative := strings.HasPrefix(field, "-")
	if negative || strings.HasPrefix(field, "+") {
		field = field[1:]
	}
	var value int32
	for i := 0; i < len(field) && field[i] >= '0' && field[i] <= '9'; i++ {
		value = value*10 + int32(field[i]-'0')
	}
	if negative {
		value = -value
	}
	return int(value)
}

func tradePairs(raw string) [][2]int {
	parts := strings.Split(protocol.Unescape(raw), "|")
	var pairs [][2]int
	for len(parts) >= 2 {
		pairs = append(pairs, [2]int{tradeInteger(parts[0], 128), tradeInteger(parts[1], 1024)})
		parts = parts[2:]
	}
	return pairs
}

func (s *server) offerTrade(r request, v *player, q *link, t *player) (outcome, []byte) {
	next := tradeState{partner: q.entry.ID, phase: 1}
	view := inventoryView{s.cfg, &v.login, int32(r.now.Unix())}
	var records strings.Builder
	for _, pair := range tradePairs(protocol.Field(r.fields, 1)) {
		slot, display := pair[0], pair[1]
		if slot < 8 || slot > 27 || len(next.items) >= 20 {
			return handled, []byte(s.cancelTrade(r.entry.ID, v))
		}
		slot += 20 * v.inventoryPage
		if !v.login.TradeItem(slot) || slices.Contains(next.offer.Items, slot) {
			continue
		}
		if display > 27 {
			display -= 20 * v.inventoryPage
		}
		item := v.login.Items[slot]
		records.WriteString(view.record(item, nil, display) + "|")
		next.offer.Items = append(next.offer.Items, slot)
		next.items = append(next.items, item)
		next.values = append(next.values, *item)
	}
	var out, notice string
	if records.Len() > 0 {
		out = textPacket("nUbJ", records.String())
	}
	for _, pair := range tradePairs(protocol.Field(r.fields, 2)) {
		slot, index := pair[0], protocol.Number(int32(pair[1]))
		pet := v.login.Pets[slot]
		if pet == nil || pet.Fields[56] != 0 || slot < 0 || slot >= 5 || slices.Contains(next.offer.Pets, slot) {
			continue
		}
		name := pet.Text[1]
		if name == "" {
			name = pet.Text[0]
		}
		if pet.Fields[8]-t.login.State.Level > 5 {
			msg := textPacket("Zd", fmt.Sprintf(s.cfg.messages[1389], t.login.State.Name, name))
			out += msg
			notice += msg
			continue
		}
		next.offer.Pets = append(next.offer.Pets, slot)
		offer := snapshotOfferedPet(pet)
		next.pets = append(next.pets, offer)
		out += textPacket("RwK "+index, offer.record)
		var skill string
		for _, id := range pet.Skills {
			if i, ok := s.cfg.data.Skills.TechIndex[id]; ok {
				skill = s.cfg.data.Skills.Techs[i].Text[0] + "|"
			}
		}
		if skill != "" {
			out += textPacket("Yq "+index, skill)
		}
	}
	next.offer.Gold = max(0, min(v.login.State.Gold, protocol.Integer(protocol.Field(r.fields, 3))))
	if next.offer.Gold > 0 {
		out += Numbers("hJq", next.offer.Gold)
	}
	out += "NdM \n"
	preview := q.stream
	if _, err := preview.Encode([]byte(out), s.dict, false); err != nil {
		return handled, []byte(s.cancelTrade(r.entry.ID, v))
	}
	v.trade = next
	if t.trade.phase == 2 {
		t.trade.phase = 1
	}
	s.sendSelection(q, []byte(out))
	return handled, []byte(notice)
}
