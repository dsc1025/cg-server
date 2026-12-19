package app

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/session"
	"strings"
)

type stallListing struct {
	position          game.Cell
	name, description string
	prices            [25]int32
	items             [20]*character.Item
	pets              [5]*character.Pet
}

type stallTarget struct {
	seller session.ID
	object game.Handle[game.Object]
	id     int32
}

func (v *player) stallBusy() bool {
	return v.walk.battle || v.walk.follower || v.walk.members != [4]session.ID{} || v.trade.phase > 0
}

func (s *server) releaseStall(v *player) {
	v.browse = stallTarget{}
	if v.stall == nil {
		return
	}
	if s.stalls[v.stall.position] == v {
		delete(s.stalls, v.stall.position)
	}
	for _, other := range s.saves.players {
		if other.browse.id == v.stallID && other.browse.object == v.presence.Object {
			other.browse = stallTarget{}
		}
	}
	v.stall, v.stallID = nil, 0
}

func (s *server) stallEvent(p *link, v *player, flag int32) {
	var notice string
	if record, err := s.playerRecord(v); err == nil {
		notice = textPacket("nsY", record)
	}
	s.nearbyPacket(p.recipient, p, notice+v.parameterPacket(200, flag))
}

func (s *server) receiveStall(r request) (outcome, []byte) {
	p := s.links[r.entry.ID.Slot]
	v := s.observer(p)
	if v == nil || p.entry != r.entry {
		return handled, nil
	}
	now := uint32(r.now.Unix())
	switch r.fields[0] {
	case "wAo":
		return handled, []byte(s.purchaseStall(p, v, int(protocol.Integer(protocol.Field(r.fields, 1))), int32(now)))
	case "ylGN":
		return handled, []byte(s.startStall(p, v, r.fields, now))
	case "JMh":
		if v.stall != nil {
			s.stallEvent(p, v, 0)
		}
		s.releaseStall(v)
		return handled, []byte(Numbers("KXhH", 0))
	case "ElVN":
		object := protocol.Integer(protocol.Field(r.fields, 1))
		for _, slot := range s.slots {
			q := s.links[slot]
			if seller := s.observer(q); seller != nil && int32(seller.presence.Object.Number()) == object {
				return s.browseStall(p, v, q, seller, object, now)
			}
		}
		v.browse = stallTarget{}
	}
	return handled, nil
}

func (s *server) startStall(p *link, v *player, fields []string, now uint32) string {
	cfg := s.cfg.primary
	reject := Numbers("Tmrx", 100)
	if cfg.Integer("stallflg", 1) == 0 {
		return reject + textPacket("Zd", s.cfg.messages[1882])
	}
	if v.inventoryPage != 0 {
		return reject + textPacket("Zd", s.cfg.messages[1890])
	}
	name, desc := protocol.Unescape(protocol.Field(fields, 1)), protocol.Unescape(protocol.Field(fields, 2))
	if len(name) > 16 || len(desc) > 64 {
		return reject
	}
	pos := cell(p)
	allowed := false
	for _, field := range strings.Split(cfg.Text("stallmaps", "1000,1500", 4096), ",") {
		if tradeInteger(field, 256) == int(pos.Floor) {
			allowed = true
			break
		}
	}
	if !allowed {
		return reject + textPacket("Zd", s.cfg.messages[1883])
	}
	if v.stallBusy() {
		return reject
	}
	out := s.dismount(p, v)
	raw := protocol.Unescape(protocol.Field(fields, 3))
	if v.stallID != 0 || len(raw) > 300 {
		return out + reject
	}
	prices := strings.Split(raw, "|")
	st := &stallListing{position: pos, name: name, description: desc}
	if len(prices) < len(st.prices) {
		return out + reject
	}
	maximum := s.goldLimit()
	for i := range st.prices {
		price := int32(tradeInteger(prices[i], 256))
		if price > maximum {
			return out + reject
		}
		st.prices[i] = price
		if i < 20 {
			if i+8 < len(v.login.Items) && i+8 < int(v.login.State.ItemLimit) {
				st.items[i] = v.login.Items[i+8]
			}
		} else {
			st.pets[i-20] = v.login.Pets[i-20]
		}
	}
	if now-v.lastStall < 6 {
		return out + Numbers("Tmrx", 3)
	}
	if len(s.stalls) >= int(cfg.Integer("stallmax", 100)) {
		return out + Numbers("Tmrx", 4)
	}
	if s.stalls[pos] != nil {
		return out + Numbers("Tmrx", 1)
	}
	if s.stalls == nil {
		s.stalls = make(map[game.Cell]*player)
	}
	s.stalls[pos] = v
	s.nextStall = s.nextStall%200000000 + 1
	v.stallID, v.stall, v.lastStall = s.nextStall, st, now
	v.walk.commands = ""
	f := v.login.State.DataFlags1
	flags := (f&0x60)>>2 | (f&0x400)>>4
	v.login.State.SetClientFlags(flags)
	s.stallEvent(p, v, 1)
	return out + Numbers("SkBD", int32(flags)) + Numbers("Tmrx", 0)
}

func stallAdjacent(p, q *link) bool {
	a, b := p.recipient, q.recipient
	dx, dy := int64(a.X)-int64(b.X), int64(a.Y)-int64(b.Y)
	return a.Scene == b.Scene && dx >= -1 && dx <= 1 && dy >= -1 && dy <= 1
}

func (s *server) browseStall(p *link, v *player, q *link, seller *player, object int32, now uint32) (outcome, []byte) {
	reply := func(code int32, fields ...string) (outcome, []byte) {
		packet := strings.TrimSuffix(Numbers("ft", code, object), "\n")
		for i := 0; i < 4; i++ {
			packet += protocol.Escape(protocol.Field(fields, i)) + " "
		}
		return handled, []byte(packet + "\n")
	}
	if !stallAdjacent(p, q) {
		v.browse = stallTarget{}
		return reply(1)
	}
	st := seller.stall
	if st == nil || seller.stallID == 0 || st.position != cell(q) {
		v.browse = stallTarget{}
		return reply(2)
	}
	if now-v.lastBrowse < 2 {
		return reply(3)
	}
	view := inventoryView{s.cfg, &seller.login, int32(now)}
	var items, pets strings.Builder
	n, m := 0, 0
	for i, item := range st.items {
		if item == nil || st.prices[i] <= 0 || i+8 >= len(seller.login.Items) || seller.login.Items[i+8] != item {
			continue
		}
		fmt.Fprintf(&items, "%d|%s|", st.prices[i], view.record(item, nil, i+8))
		n++
	}
	prefix := "0|"
	if n > 0 {
		prefix = fmt.Sprintf("%02d|", n)
	}
	for i, pet := range st.pets {
		if pet == nil || st.prices[20+i] <= 0 || seller.login.Pets[i] != pet {
			continue
		}
		status, err := petSummaryPayload(&seller.login, i, s.cfg.data, max(1, int(s.cfg.primary.Integer("maxlevel", 130))))
		if err != nil {
			return failed, nil
		}
		var skills strings.Builder
		count := 0
		for _, id := range pet.Skills {
			if index, ok := s.cfg.data.Skills.TechIndex[id]; id != -1 && ok {
				skills.WriteString(shortField(fmt.Sprintf("%d|%s|", count, s.cfg.data.Skills.Techs[index].Text[0]), 63))
				count++
			}
		}
		record := fmt.Sprintf("%d|%d|%s%s0|2000|5|%d|%02d|%s", st.prices[20+i], i, status, petDetailPrefix(&seller.login, i, -917505), pet.Fields[42], count, shortField(skills.String(), 255))
		pets.WriteString(shortField(record, 1023))
		m++
	}
	v.browse = stallTarget{q.entry.ID, seller.presence.Object, seller.stallID}
	v.lastBrowse = now
	return reply(0, st.name, st.description, shortField(prefix+items.String()+"|", 8191), shortField(fmt.Sprintf("%d|%s", m, pets.String()), 8191))
}
