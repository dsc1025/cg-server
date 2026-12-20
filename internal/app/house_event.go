package app

import (
	"strings"
	"time"

	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/resource"
)

func (s *server) tickHouses(t game.Tick) error {
	now := t.Game.Unix()
	if s.houseChecked == uint32(now) {
		return nil
	}
	s.houseChecked = uint32(now)
	owner := func(room int32, c resource.HouseContract) (*game.Presence, *character.Login, bool) {
		for id, v := range s.saves.players {
			a := &v.login.State
			if a.HouseID != room || a.CDKey != c.Account || a.Registration != c.Registration {
				continue
			}
			p := s.links[id.Slot]
			if v.houseSave != nil || p == nil || p.eof || s.observer(p) != v || p.entry.ID != id {
				return nil, nil, false
			}
			return v.presence, &v.login, true
		}
		return nil, nil, true
	}
	exit := func(floor int32, to game.Cell) {
		for _, slot := range s.slots {
			p := s.links[slot]
			if s.observer(p) != nil && cell(p).Map == 3 && cell(p).Floor == floor {
				s.transferPlayers(p, point(to), t.Game, false, nil)
			}
		}
	}
	s.world.ExpireHouses(now, owner, exit, s.npcChange)
	return nil
}

func (s *server) receiveHouseEvent(q request) (outcome, []byte) {
	n := func(i int) int32 { return protocol.Integer(protocol.Field(q.fields, i)) }
	event := n(1)
	if len(q.fields) < 6 || event != 10 && event != 11 {
		return unmatched, nil
	}
	p := s.links[q.entry.ID.Slot]
	v := s.observer(p)
	if event == 10 && (v == nil || p.recipient.Scene.Map != 3) {
		return unmatched, nil
	}
	if v == nil || p.entry != q.entry {
		return handled, nil
	}
	s.verifyWalk(p, v, n(3), n(4))
	v.walk.commands = ""
	c := cell(p)
	if d := n(5); d >= 0 && d < 8 {
		c.X += offsets[d][0]
		c.Y += offsets[d][1]
	}
	var success int32
	if s.useHouseDoor(p, v, c, event, q.now) {
		success = 1
	}
	return handled, []byte(Numbers("EZ", n(2), success))
}

func (s *server) useHouseDoor(p *link, v *player, c game.Cell, event int32, now time.Time) bool {
	to, ok := s.houseDestination(v, c, event, now.Unix())
	if !ok || !s.transferPlayers(p, point(to), now, false, nil) {
		return false
	}
	if event == 11 {
		s.world.RestoreHouse(v.presence, &v.login, int32(now.Unix()), s.cfg.primary, s.fieldPetNotice)
	}
	return true
}

func (s *server) houseDestination(v *player, c game.Cell, event int32, now int64) (game.Cell, bool) {
	var id int32
	if event == 10 {
		if c.Map != 3 || !s.contains(c) {
			return game.Cell{}, false
		}
		m := s.cfg.data.FindMap(point(c).Location)
		i := int(c.Y)*m.Width + int(c.X)
		if i >= len(m.Tiles) || m.Tiles[i] != 0x735 {
			return game.Cell{}, false
		}
		id = m.HouseRoom
	} else {
		for _, h := range s.world.Objects.At(c) {
			n := s.world.NPC(h)
			if n == nil || n.State.WhichType != 46 || n.Definition == nil {
				continue
			}
			first, rest, _ := strings.Cut(n.Definition.Argument, "|")
			second, _, _ := strings.Cut(rest, "|")
			if len(first) >= 256 || len(second) >= 256 {
				return game.Cell{}, false
			}
			required, _, _ := eventNumber(strings.TrimSpace(first))
			id, _, _ = eventNumber(strings.TrimSpace(second))
			for _, room := range s.cfg.data.Rooms {
				if room[0] == id && room[1] == 0 && required == 0 {
					required = 1
					break
				}
			}
			if required != 0 && (required != 1 || !s.world.HouseEntryAllowed(&v.login.State, id, now)) {
				return game.Cell{}, false
			}
			break
		}
	}
	if id <= 0 {
		return game.Cell{}, false
	}
	if event == 11 {
		return s.world.HouseInstance(id, v.presence.Actor.Number())
	}
	for _, r := range s.cfg.data.Rooms {
		if r[0] != id {
			continue
		}
		return game.Cell{Map: r[3], Floor: r[4], X: r[5], Y: r[6]}, true
	}
	return game.Cell{}, false
}
