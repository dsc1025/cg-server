package app

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/resource"
	"slices"
	"strings"
)

func (s *server) profileBase(id int32) *resource.EnemyBase {
	if id < 1 || id > 959 || s.cfg.data.Enemies == nil {
		return nil
	}
	for i := range s.cfg.data.Enemies.Bases {
		base := &s.cfg.data.Enemies.Bases[i]
		if base.Fields[32] == id {
			return base
		}
	}
	return nil
}

func (s *server) profilePacket(l *character.Login, id int32, nameOnly bool) string {
	bit := uint32(id) - 1
	if bit >= 959 || uint32(l.State.Album[bit>>5])&(1<<(bit&31)) == 0 {
		return ""
	}
	base := s.profileBase(id)
	if base == nil {
		return ""
	}
	if nameOnly {
		return textPacket("Dn "+protocol.Number(id), base.Name)
	}
	f := &base.Fields
	fields := [15]int32{id, f[29], f[34], f[24], f[3], 14: f[28]}
	for i, value := range f[4:9] {
		fields[5+i] = min(9, (value-1)/5)
	}
	for i, value := range f[14:18] {
		fields[10+i] = value / 10
	}
	return strings.TrimSuffix(Numbers("dM", fields[:]...), "\n") + protocol.Escape(s.cfg.data.Messages[f[33]]) + " " + protocol.Escape(base.Name) + " \n"
}

func (s *server) receiveProfileQuery(q request) (outcome, []byte) {
	p := s.links[q.entry.ID.Slot]
	v := s.observer(p)
	if v == nil || p.entry != q.entry {
		return handled, nil
	}
	id := protocol.Integer(protocol.Field(q.fields, 1))
	return handled, []byte(s.profilePacket(&v.login, id, q.fields[0] == "LaR"))
}

func (s *server) openProfileCard(p *link, v *player, item *character.Item) (outcome, []byte) {
	if !item.ArgumentValid() {
		return failed, nil
	}
	id := itemNumber(item.Text[3])
	bit := uint32(id) - 1
	if bit >= 959 {
		return handled, nil
	}
	if uint32(v.login.State.Album[bit>>5])&(1<<(bit&31)) != 0 {
		return handled, []byte(textPacket("Zd", s.cfg.messages[1352]))
	}
	if s.cfg.data.Enemies == nil {
		return failed, nil
	}
	base := s.profileBase(id)
	if base == nil {
		return handled, nil
	}
	msg := fmt.Sprintf(s.cfg.messages[1351], id, base.Name)
	if len(base.Name) >= 32 || len(msg) >= 1024 {
		return failed, nil
	}
	result, reply := s.commitItem(p, v, func(*character.Login) (string, bool) {
		return strings.TrimSuffix(Numbers("BZ", 0, 3, 20, -1), "\n") + protocol.Escape(msg) + " \n", true
	})
	if result == handled && p.entry.OpenWindow(-1, 20, 2, 1) {
		v.profileCard, v.profileID = item, id
	}
	return result, reply
}

func (s *server) receiveProfileWindow(q request) (outcome, []byte) {
	n := func(i int) int32 { return protocol.Integer(protocol.Field(q.fields, i)) }
	if n(3) != 20 {
		return unmatched, nil
	}
	p := s.links[q.entry.ID.Slot]
	v := s.observer(p)
	if v == nil || p.entry != q.entry || v.profileCard == nil {
		return handled, nil
	}
	card, id := v.profileCard, v.profileID
	v.profileCard = nil
	s.verifyWalk(p, v, n(1), n(2))
	if q.entry.Closing || v.walk.battle || n(5) != 1 {
		return handled, nil
	}
	now := int32(q.now.Unix())
	s.expireInventory(p, v, now)
	slot := slices.Index(v.login.Items, card)
	bit := uint32(id) - 1
	if q.entry.Closing || slot < 8 || slot >= int(v.login.State.ItemLimit) || card.Fields[68] == 1 && card.Fields[69] < now ||
		bit >= 959 || uint32(v.login.State.Album[bit>>5])&(1<<(bit&31)) != 0 {
		return handled, nil
	}
	var out string
	if !s.world.EditAssets(v.presence, &v.login, func(l *character.Login) bool {
		l.Items[slot] = nil
		l.State.Album[bit>>5] |= 1 << (bit & 31)
		view := inventoryView{s.cfg, l, now}
		out = view.slots(v.inventoryPage, slot) + s.profilePacket(l, id, false) + Numbers("IYo", id)
		preview := p.stream
		_, err := preview.Encode([]byte(out), s.dict, false)
		return err == nil
	}) {
		return failed, nil
	}
	return handled, []byte(out)
}
