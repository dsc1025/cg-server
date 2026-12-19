package app

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/protocol"
	"slices"
	"strings"
	"time"
)

func (s *server) shovelMessage(c game.Cell, item *character.Item, id int32) string {
	m := s.cfg.data.FindMap(point(c).Location)
	if m == nil {
		return ""
	}
	location, _, _ := strings.Cut(m.Name, "|")
	name := item.Text[0]
	if item.Fields[4]&1 != 0 && item.Text[2] != "" {
		name = item.Text[2]
	} else if item.Fields[63] != 0 {
		name = item.Text[1]
	}
	return textPacket("Zd", fmt.Sprintf(s.cfg.messages[id], name, location, c.X, c.Y))
}

func (s *server) useShovel(p *link, v *player, slot int, at time.Time) (outcome, []byte) {
	for _, h := range s.world.Objects.At(cell(p)) {
		item := s.world.Objects.Appearance(h).Item
		if item == nil || item.Fields[4]&4 == 0 {
			continue
		}
		out, result := s.pickItem(p, v, h, item, at)
		if result != 0 {
			return handled, []byte(out)
		}
	}
	object := int32(v.presence.Object.Number())
	result, reply := s.commitItem(p, v, func(*character.Login) (string, bool) {
		return strings.TrimSuffix(Numbers("BZ", 29, 0, 370, object), "\n") + fmt.Sprintf("%d \n", slot), true
	})
	if result == handled && p.entry.OpenWindow(object, 370, 2, 0, 1) {
		v.shovel = v.login.Items[slot]
	}
	return result, reply
}

func (s *server) receiveShovelWindow(q request) (outcome, []byte) {
	n := func(i int) int32 { return protocol.Integer(protocol.Field(q.fields, i)) }
	if n(3) != 370 {
		return unmatched, nil
	}
	p := s.links[q.entry.ID.Slot]
	v := s.observer(p)
	if v == nil || p.entry != q.entry || v.shovel == nil {
		return handled, nil
	}
	shovel := v.shovel
	v.shovel = nil
	s.verifyWalk(p, v, n(1), n(2))
	now := int32(q.now.Unix())
	s.expireInventory(p, v, now)
	var slot int
	if _, err := fmt.Sscanf(protocol.Unescape(protocol.Field(q.fields, 6)), "%d", &slot); err != nil || slot < 8 || v.walk.battle || v.login.State.DataFlags1&1 != 0 || !slices.Contains(v.login.Items, shovel) {
		return handled, nil
	}
	return handled, []byte(s.dropItem(p, v, slot, now, true))
}
