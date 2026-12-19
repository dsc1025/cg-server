package app

import (
	"fmt"
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/protocol"
	"github.com/dsc1025/cg-server/internal/resource"
	"slices"
	"strings"
)

type playerProfile struct {
	visibility int32
	fields     [3]int32
	texts      [4]string
	contacts   [20]character.Key
}

func (s *server) profilePlayer(index int32) (*link, *player) {
	presence := s.world.Profile(index)
	if presence == nil {
		return nil, nil
	}
	actor, ok := s.world.Player(presence.Actor)
	if !ok {
		return nil, nil
	}
	p := s.links[actor.Session.Slot]
	v := s.observer(p)
	if v == nil || v.presence != presence {
		return nil, nil
	}
	return p, v
}

func (s *server) adjustProfile(v *player, add bool) {
	d := s.cfg.data
	f := v.profile.fields
	d.Profile.Adjust(f[0], 0, add)
	d.Profile.Adjust(f[1], 1, add)
	d.About.Adjust(f[2], 2, add)
}

func (s *server) removeProfileContact(v *player, p *link, t *player) {
	i := slices.Index(t.profile.contacts[:], v.lock.Key)
	if i < 0 {
		return
	}
	t.profile.contacts[i] = character.Key{}
	if s.observer(p) == t {
		s.sendSelection(p, []byte(textPacket("cNB", fmt.Sprintf("%d|%s", s.world.ProfileIndex(v.presence), v.login.State.Name))))
	}
}

func (s *server) closeProfile(v *player) {
	if v.presence == nil || s.world.ProfileIndex(v.presence) < 0 {
		return
	}
	for id, t := range s.saves.players {
		if t != v && s.world.ProfileIndex(t.presence) >= 0 {
			s.removeProfileContact(v, s.links[id.Slot], t)
		}
	}
	if v.profile.visibility != 0 {
		s.adjustProfile(v, false)
	}
	v.profile = playerProfile{}
}

func profileCategories(op string, c resource.Categories) string {
	var b strings.Builder
	fmt.Fprintf(&b, "%d|", c.Version)
	for _, e := range c.Entries {
		row := loginText(fmt.Sprintf("%d|%d|%s|", e.ID, e.Value, e.Text), 255)
		if b.Len()+len(row) > 2046 {
			break
		}
		b.WriteString(row)
	}
	return textPacket(op, strings.TrimSuffix(b.String(), "|"))
}

func (s *server) profileTarget(owner *player, mode, value int32) *player {
	var key character.Key
	switch mode {
	case 0:
		if value < 0 || value >= 60 {
			return nil
		}
		key = owner.bundle.AddressBook()[value].Key
		if key.Account == "" {
			return nil
		}
	case 1:
		if owner.login.State.GuildID <= 0 || value < 0 {
			return nil
		}
	case 2:
		_, target := s.profilePlayer(value)
		return target
	case 3:
		if value < 0 {
			return nil
		}
	default:
		return nil
	}
	for _, slot := range s.slots {
		t := s.observer(s.links[slot])
		if t == nil {
			continue
		}
		a := &t.login.State
		switch mode {
		case 0:
			if t.lock.Key == key && a.Registration == key.Registration {
				return t
			}
		case 1:
			if a.GuildID == owner.login.State.GuildID && a.Sequence == value {
				return t
			}
		case 3:
			if int32(t.presence.Object.Number()) == value && t.stallID <= 0 {
				return t
			}
		}
	}
	return nil
}

func (s *server) profileDetail(v *player, mode, value int32) (outcome, []byte) {
	t := s.profileTarget(v, mode, value)
	if t == nil {
		return handled, nil
	}
	a := &t.login.State
	f := &t.profile
	if mode != 2 && t.trial < 8 || f.visibility == 0 {
		return handled, []byte(textPacket("Zd", fmt.Sprintf(s.cfg.messages[1321], a.Name)))
	}
	skills := s.cfg.data.Skills
	if skills == nil {
		return failed, nil
	}
	i, ok := skills.JobIndex[a.MainJob]
	if !ok || i < 0 || i >= len(skills.Jobs) {
		return failed, nil
	}
	e, n := protocol.Escape, protocol.Number
	fields := []string{"DpSY", e(a.Name), n(a.Level), e(skills.Jobs[i].Names[0]), e(a.OwnTitle), e(t.guildName), n(a.FaceImageNumber)}
	for i, id := range f.fields {
		fields = append(fields, n(id), e(f.texts[i]))
	}
	return handled, []byte(strings.Join(append(fields, e(f.texts[3])), " ") + " \n")
}

func (s *server) receiveProfile(q request) (outcome, []byte) {
	p := s.links[q.entry.ID.Slot]
	v := s.observer(p)
	if v == nil || p.entry != q.entry {
		return handled, nil
	}
	num := func(i int) int32 { return protocol.Integer(protocol.Field(q.fields, i)) }
	text := func(i int) string { return protocol.Unescape(protocol.Field(q.fields, i)) }
	f := &v.profile
	value := num(1)
	switch q.fields[0] {
	case "HoW":
		var out string
		if value&1 != 0 {
			out += profileCategories("eZT", s.cfg.data.Profile)
		}
		if value&2 != 0 {
			out += profileCategories("IUn", s.cfg.data.About)
		}
		return handled, []byte(out)
	case "TLKH":
		return s.profileDetail(v, value, num(2))
	case "Ot":
		if v.stallID > 0 {
			return handled, nil
		}
		counted := v.trial >= 8 && f.visibility != 0
		if counted {
			s.adjustProfile(v, false)
		}
		for i := range f.fields {
			f.fields[i] = num(i*2 + 1)
			f.texts[i] = loginText(text(i*2+2), 29)
		}
		f.texts[3] = loginText(text(7), 119)
		if counted {
			s.adjustProfile(v, true)
		}
	case "lz":
		if v.trial < 8 || value == f.visibility {
			return handled, nil
		}
		if (value != 0) != (f.visibility != 0) {
			s.adjustProfile(v, value != 0)
		}
		f.visibility = value
		record, err := s.playerRecord(v)
		if err != nil {
			return failed, nil
		}
		s.nearbyPacket(p.recipient, nil, textPacket("nsY", record))
	case "wD":
		peer, target := s.profilePlayer(value)
		if target == nil || target.login.State.Name != text(2) {
			return handled, nil
		}
		if i := slices.Index(f.contacts[:], target.lock.Key); i >= 0 {
			f.contacts[i] = character.Key{}
		}
		s.removeProfileContact(v, peer, target)
	default:
		return unmatched, nil
	}
	return handled, nil
}
