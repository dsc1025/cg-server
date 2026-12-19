package app

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/session"
	"slices"
	"strings"
	"time"
)

func (v *player) displayPet() {
	v.displaySlot = -1
	v.petFrame = -1
	v.petDirection = v.login.State.Dir
	for i := 0; i < 5; i++ {
		p := v.login.Pets[i]
		if p == nil || p.Fields[70]&16 == 0 {
			continue
		}
		if slices.Contains(p.Skills[:], 25600) {
			v.displaySlot = i
		} else {
			p.Fields[70] &^= 16
		}
	}
}
func (s *server) playerRecord(v *player) (string, error) {
	a := &v.login.State
	obj, ok := s.world.Objects.Get(v.presence.Object)
	if !ok || obj.Fields[0] != 1 || obj.Fields[1] != int32(v.presence.Actor.Number()) {
		return "", protocol.ErrFrame
	}
	effects := v.login.Effects
	extra, flags := s.headEffects(effects)
	if v.displaySlot >= 0 && v.login.Pets[v.displaySlot] == nil {
		return "", protocol.ErrFrame
	}
	if v.displaySlot >= 0 && !v.walk.follower && v.walk.members == [4]session.ID{} {
		pet := v.login.Pets[v.displaySlot]
		name := pet.Text[1]
		if name == "" {
			name = pet.Text[0]
		}
		frame := (v.petDirection+1)*10 + v.petFrame + 1
		extra += fmt.Sprintf("|%d|%d|%d|%d|%s", pet.Fields[1], frame, pet.Fields[8], pet.Fields[38], name)
		flags |= 4
	}
	title := ""
	if n := a.IndexOfEqTitle; n >= 0 && n < 48 && v.login.Titles[n].ID >= 0 {
		title = v.login.Titles[n].Text
	}
	color := a.NameColor
	if v.profile.visibility == 1 {
		color = 8
	}
	record := fmt.Sprintf("1|%s|%d|%d|%d|%d|%d|%d|%s|%s|0|0|%d|%s|0|0|%d%s", protocol.Number(int32(v.presence.Object.Number())), obj.Fields[3], obj.Fields[4], a.Dir, a.BaseImageNumber, a.Level, color, prepared(a.Name, 255), prepared(a.OwnTitle+"|"+v.guildName+"|"+v.guildTitle, 255), a.PopupNameColor, prepared(title, 255), flags, extra)
	if len(record) >= 512 {
		return "", protocol.ErrFrame
	}
	return record, nil
}
func (v *player) injuryPacket() string {
	pet := v.login.Pets[v.displaySlot]
	if pet == nil {
		return ""
	}
	injured := 0
	if pet.Fields[38] != 0 {
		injured = 1
	}
	a := &v.login.State
	return textPacket("NI", fmt.Sprintf("%s|%d|%d|48|%d|%d", protocol.Number(int32(v.presence.Object.Number())), a.X, a.Y, a.Dir, injured))
}
func (s *server) observer(p *link) *player {
	if p == nil || p.entry == nil || p.entry.Closing || p.entry.Upstream || s.links[p.entry.ID.Slot] != p || s.table.Find(p.entry.ID) != p.entry || !p.entry.Owns(p.owner) || p.recipient.ID != p.entry.ID {
		return nil
	}
	v := s.saves.players[p.entry.ID]
	if v == nil || v.presence == nil || v.lock.Key != p.owner || v.login.State.WhichType != 1 || v.unavailable {
		return nil
	}
	a, ok := s.world.Player(v.presence.Actor)
	if !ok || a.Session != p.entry.ID || a.Key != p.owner {
		return nil
	}
	obj, ok := s.world.Objects.Get(v.presence.Object)
	r := p.recipient
	if !ok || obj.Fields[0] != 1 || obj.Fields[1] != int32(v.presence.Actor.Number()) || obj.Cell() != (game.Cell{Map: r.Scene.Map, Floor: r.Scene.Floor, X: r.X, Y: r.Y}) {
		return nil
	}
	return v
}
func inView(source, target game.Recipient, remove bool) bool {
	if remove {
		dx, dy := int64(target.X)-int64(source.X), int64(target.Y)-int64(source.Y)
		return source.ID != target.ID && target.Scene == source.Scene && dx >= -18 && dx <= 28 && dy >= -18 && dy <= 28
	}
	return (game.Audience{Scope: game.Nearby, Source: source, Radius: 11}).Includes(target)
}
func (s *server) viewers(source game.Recipient, remove bool, visit func(*link, *player)) {
	for _, slot := range s.slots {
		p := s.links[slot]
		if p == nil || !inView(source, p.recipient, remove) {
			continue
		}
		if v := s.observer(p); v != nil {
			visit(p, v)
		}
	}
}
func (s *server) visiblePlayers(source game.Recipient) (string, error) {
	visible := make(map[game.Handle[game.Object]]*player)
	s.viewers(source, false, func(p *link, v *player) {
		if p.entry.ID != source.ID {
			visible[v.presence.Object] = v
		}
	})
	var b, events strings.Builder
	for x := source.X - 11; x <= source.X+11; x++ {
		for y := source.Y - 11; y <= source.Y+11; y++ {
			for _, h := range s.world.Objects.At(game.Cell{Map: source.Scene.Map, Floor: source.Scene.Floor, X: x, Y: y}) {
				v := visible[h]
				var record string
				var err error
				if v != nil {
					record, err = s.playerRecord(v)
				} else {
					record, err = s.objectRecord(h)
				}
				if record == "" && err == nil {
					continue
				}
				if err != nil {
					return "", err
				}
				if b.Len()+len(record)+1 <= 57333 {
					b.WriteString(record)
					b.WriteByte('\t')
					if v != nil && v.stallID != 0 {
						events.WriteString(v.parameterPacket(200, 1))
					}
				}
			}
		}
	}
	if b.Len() == 0 {
		return "", nil
	}
	return textPacket("nsY", strings.TrimSuffix(b.String(), "\t")) + events.String(), nil
}
func (s *server) removePlayer(id session.ID, v *player) {
	s.clearFollow(id, v)
	if v.battle != (battleHandle{}) {
		s.leaveCombat(id, v, true)
	}
	s.releaseStall(v)
	if s.draining {
		return
	}
	s.cancelTrade(id, v)
	s.closeProfile(v)
	s.guildPresence(v, false, time.Now())
	s.contactPresence(v, false)
	if v.presence != nil {
		for _, h := range v.presence.FieldPets {
			if h != (game.Handle[game.Object]{}) {
				s.fieldPetNotice(h, true)
			}
		}
	}
	p := s.links[id.Slot]
	if p == nil || p.recipient.ID != id || v.presence == nil {
		return
	}
	p.batch = protocol.Batch{}
	s.leaveParty(p, v)
	packet := []byte(Numbers("uSB", int32(v.presence.Object.Number())))
	s.viewers(p.recipient, true, func(other *link, _ *player) { s.sendSelection(other, packet) })
}

func (s *server) visibilityChange(p *link, before game.Recipient) error {
	v := s.observer(p)
	if v == nil || before.ID != p.entry.ID {
		return protocol.ErrFrame
	}
	type delivery struct {
		link   *link
		packet string
	}
	var pending []delivery
	var removed []int
	var inbound, events strings.Builder
	var added []string
	var own string
	for _, slot := range s.slots {
		other := s.links[slot]
		if other == p {
			continue
		}
		target := s.observer(other)
		if target == nil {
			continue
		}
		was, now := inView(before, other.recipient, false), inView(p.recipient, other.recipient, false)
		if was == now {
			continue
		}
		if !now {
			removed = append(removed, target.presence.Object.Number())
			pending = append(pending, delivery{link: other})
			continue
		}
		if own == "" {
			record, err := s.playerRecord(v)
			if err != nil {
				return err
			}
			own = textPacket("nsY", record) + v.injuryPacket()
		}
		record, err := s.playerRecord(target)
		if err != nil {
			return err
		}
		added = append(added, record)
		if target.stallID != 0 {
			events.WriteString(target.parameterPacket(200, 1))
		}
		pending = append(pending, delivery{other, own})
	}
	for _, side := range []struct {
		from, to game.Recipient
		enter    bool
	}{{before, p.recipient, true}, {p.recipient, before, false}} {
		for x := side.to.X - 11; x <= side.to.X+11; x++ {
			for y := side.to.Y - 11; y <= side.to.Y+11; y++ {
				target := side.to
				target.X, target.Y = x, y
				if inView(side.from, target, false) {
					continue
				}
				for _, h := range s.world.Objects.At(game.Cell{Map: target.Scene.Map, Floor: target.Scene.Floor, X: x, Y: y}) {
					rec, err := s.objectRecord(h)
					if err != nil {
						return err
					}
					if rec == "" {
						continue
					}
					if side.enter {
						added = append(added, rec)
					} else {
						removed = append(removed, h.Number())
					}
				}
			}
		}
	}
	for _, n := range removed {
		if !p.batch.Remove(int32(n)) {
			return protocol.ErrFrame
		}
	}
	if len(removed) > 0 && !s.flushBatch(p) {
		return protocol.ErrFrame
	}
	if len(added) > 0 {
		inbound.WriteString(textPacket("nsY", strings.Join(added, "\t")))
		inbound.WriteString(events.String())
	}
	if inbound.Len() > 0 {
		s.sendSelection(p, []byte(inbound.String()))
		if p.entry.Closing {
			return protocol.ErrFrame
		}
	}
	for _, d := range pending {
		if d.packet == "" {
			s.sendRemoval(d.link, v.presence.Object.Number())
			continue
		}
		s.sendSelection(d.link, []byte(d.packet))
	}
	return nil
}
