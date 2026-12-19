package app

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
	"strings"
	"time"
)

func (s *server) startItemEncounter(p *link, kind int, at time.Time) {
	s.createEncounter(p, game.EncounterRequest{Kind: kind}, at)
}

func (s *server) bombAttack(p *link, v *player, item *character.Item, at time.Time) {
	if s.itemEncounter == nil || len(s.world.Objects.At(game.Cell{Floor: 777, X: item.Fields[46], Y: item.Fields[47]})) == 0 {
		return
	}
	radius := v.login.State.ChatVolume
	if radius >= 6 {
		radius = 3
	}
	if radius < 0 {
		return
	}
	c := cell(p)
	for dx := -radius; dx <= radius; dx++ {
		for dy := -radius; dy <= radius; dy++ {
			target := c
			target.X += dx
			target.Y += dy
			for _, h := range s.world.Objects.At(target) {
				for _, slot := range s.slots {
					t := s.observer(s.links[slot])
					if t != nil && t != v && t.login.State.WhichType == 1 && !t.walk.battle && t.presence.Object == h {
						s.itemEncounter(s.links[slot], 1, at)
						break
					}
				}
			}
		}
	}
}

func (s *server) useKey(p *link, v *player, at time.Time, slot int) (outcome, []byte) {
	key := v.login.Items[slot]
	if key.Fields[3] != 28 {
		return handled, nil
	}
	if !key.ArgumentValid() {
		return failed, nil
	}
	targets := map[int32]bool{}
	for i, field := range strings.Split(key.Text[3], ",") {
		if i == 16 {
			break
		}
		targets[itemNumber(field)] = true
	}
	message := int32(843)
	var box *character.Item
	var handle game.Handle[game.Object]
	matched := false
	for _, h := range s.world.Objects.At(frontCell(p, v)) {
		item := s.world.Objects.Appearance(h).Item
		if item == nil || item.Fields[3] != 27 {
			continue
		}
		message = 841
		matched = matched || targets[item.Fields[0]]
		box, handle = item, h
	}
	if !matched {
		return handled, []byte(textPacket("Zd", s.cfg.messages[message]))
	}
	out, result := s.openBox(p, v, handle, box, at, slot, -1)
	if result < 0 {
		return failed, nil
	}
	return handled, []byte(out)
}

func (s *server) openBox(p *link, v *player, h game.Handle[game.Object], box *character.Item, at time.Time, key, carried int) (string, int) {
	now := int32(at.Unix())
	if s.itemRoll == nil {
		return "", -1
	}
	party := map[*game.Presence]*character.Login{}
	var links []*link
	var members []*player
	for _, id := range s.partyIDs(p, v) {
		q, t, _ := s.resolveTarget(p, v, itemTarget{id: id, scene: p.recipient.Scene})
		if t == nil || party[t.presence] != nil {
			continue
		}
		links, members = append(links, q), append(members, t)
		party[t.presence] = &t.login
	}
	if party[v.presence] == nil {
		return "", -1
	}
	id, rank := box.Fields[0], box.Fields[72]
	out := map[*player]string{}
	kind := 0
	if !s.world.OpenBox(h, box, party, func() bool {
		view := inventoryView{s.cfg, &v.login, now}
		available := s.world.FreeItemSlots()
		if key >= 0 {
			v.login.ConsumeItem(key)
			if v.login.Items[key] == nil {
				available++
			}
			out[v] = view.slots(v.inventoryPage, key)
		}
		if carried >= 0 {
			v.login.Items[carried] = box
		}
		n := s.itemRoll(1, 100)
		if n < 1 || n > 100 {
			return false
		}
		if id == 18002 && n <= 10 {
			kind = 2
		} else if id == 18004 && n <= 50 {
			kind = 3
		}
		var ids []int32
		if kind == 0 {
			ids = s.boxCandidates(id, len(members), int(rank))
		}
		for _, t := range members {
			if kind != 0 {
				out[t] += textPacket("Zd", s.cfg.messages[842])
			} else {
				out[t] += textPacket("Zd", s.cfg.messages[838]) + s.awardBox(t, now, rank, ids, &available)
			}
		}
		if carried >= 0 {
			v.login.Items[carried] = nil
			out[v] += view.slots(v.inventoryPage, carried)
		}
		for i, q := range links {
			preview := q.stream
			if _, err := preview.Encode([]byte(out[members[i]]), s.dict, false); err != nil {
				return false
			}
		}
		return true
	}) {
		return "", -1
	}
	s.boxes.remove(h)
	for i, q := range links {
		if q != p {
			s.sendSelection(q, []byte(out[members[i]]))
		}
	}
	s.nearbyPacket(p.recipient, nil, Numbers("uSB", int32(h.Number())))
	if kind != 0 && s.itemEncounter != nil {
		s.itemEncounter(links[0], kind, at)
	}
	return out[v], 1
}
