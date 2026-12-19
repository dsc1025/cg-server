package app

import (
	"github.com/dsc1025/cg-server/internal/game"
	"github.com/dsc1025/cg-server/internal/session"
	"slices"
)

type partyCandidate struct {
	id     session.ID
	object game.Handle[game.Object]
}

func (s *server) partyLeader(ref partyCandidate) (*link, *player) {
	p := s.links[ref.id.Slot]
	v := s.observer(p)
	if v == nil || p.entry.ID != ref.id || v.presence.Object != ref.object {
		return nil, nil
	}
	if !v.walk.follower {
		return p, v
	}
	id := s.partyIDs(p, v)[0]
	q := s.links[id.Slot]
	leader := s.observer(q)
	if leader == nil || q.entry.ID != id || leader.walk.follower || !slices.Contains(leader.walk.members[:], ref.id) {
		return nil, nil
	}
	return q, leader
}

func acceptsParty(v *player) bool {
	return v != nil && !v.walk.battle && v.login.State.DataFlags1&8 != 0 && slices.Contains(v.walk.members[:], session.ID{})
}

func (s *server) partyCandidates(p *link, v *player) bool {
	w := &v.walk
	w.candidates = nil
	if w.battle || w.follower || w.members != [4]session.ID{} {
		return false
	}
	found := false
	for _, h := range s.world.Objects.At(frontCell(p, v)) {
		for _, slot := range s.slots {
			q := s.links[slot]
			other := s.observer(q)
			if other == nil || other.presence.Object != h {
				continue
			}
			ref := partyCandidate{q.entry.ID, h}
			_, leader := s.partyLeader(ref)
			if leader != nil {
				found = true
				if acceptsParty(leader) && other.login.State.OtherFlags&0x40 == 0 && !s.world.Objects.Appearance(h).Hidden {
					w.candidates = append(w.candidates, ref)
					if len(w.candidates) == 10 {
						return true
					}
				}
			}
			break
		}
	}
	return found
}

func (s *server) selectParty(p *link, v *player, index int) (*link, *player) {
	refs := v.walk.candidates
	v.walk.candidates = nil
	if index < 1 || index > len(refs) || v.walk.follower || v.walk.battle || v.walk.members != [4]session.ID{} {
		return nil, nil
	}
	q, leader := s.partyLeader(refs[index-1])
	if !acceptsParty(leader) || q == p || q.recipient.Scene != p.recipient.Scene {
		return nil, nil
	}
	dx, dy := q.recipient.X-p.recipient.X, q.recipient.Y-p.recipient.Y
	if dx < -1 || dx > 1 || dy < -1 || dy > 1 {
		return nil, nil
	}
	return q, leader
}
