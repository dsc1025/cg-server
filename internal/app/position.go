package app

import (
	"github.com/dsc1025/cg-server/internal/character"
	"github.com/dsc1025/cg-server/internal/resource"
)

type positionRules struct {
	data           *resource.Data
	server         int32
	timeout, retry uint32
	roll           resource.Random
}

const savedPosition = 1 << 9

func (r positionRules) saved(s *character.State, now uint32) (int, error) {
	if s.DataFlags1&savedPosition == 0 || uint32(s.LastSaveTime)+r.timeout < now {
		return 0, nil
	}
	if s.TimeOutServerNumber != r.server {
		return 2, nil
	}
	if s.MapID == 3 {
		return 4, nil
	}
	loc := resource.Location{Group: int(s.MapID), Floor: uint32(s.Floor)}
	if s.MapID == 1 {
		if s.TimeOutDungeonID < 1 {
			return 0, nil
		}
		if r.data.DungeonSequence(loc) != s.TimeOutDungeonID {
			return 3, nil
		}
	}
	if !r.data.Walkable(loc, int(s.X), int(s.Y)) {
		return 4, nil
	}
	if penalty := int(s.DataFlags1 >> 16 & 255); penalty != 0 {
		if r.roll == nil {
			return 0, character.ErrStatus
		}
		v := r.roll(5, 8)
		if v < 5 || v > 8 {
			return 0, character.ErrStatus
		}
		if v <= penalty {
			return 4, nil
		}
	}
	return 1, nil
}
func (r positionRules) resolve(s *character.State, now uint32, blocked bool) (int, error) {
	if r.data == nil {
		return 0, character.ErrStatus
	}
	result, err := r.saved(s, now)
	if err != nil {
		return 0, err
	}
	if result != 1 {
		if !chooseLoginPoint(s, r.data.Travel.Points, r.roll) {
			return 0, character.ErrStatus
		}
		s.DataFlags1 &= 0xffff
	}
	s.DataFlags1 &^= savedPosition | 1
	if blocked {
		s.MapID, s.Floor, s.X, s.Y = 0, 900, 1, 1
	}
	s.HP = max(1, s.HP)
	if s.X < 0 || s.Y < 0 {
		s.X, s.Y = 1, 1
	}
	return result, nil
}
func (r positionRules) logout(s *character.State, now, login uint32) {
	if s.DataFlags1&savedPosition == 0 {
		return
	}
	s.TimeOutDungeonID = 0
	if s.MapID == 1 {
		s.TimeOutDungeonID = r.data.DungeonSequence(resource.Location{Group: 1, Floor: uint32(s.Floor)})
	}
	s.TimeOutServerNumber = r.server
	var count uint32
	if now-login < r.retry {
		count = (s.DataFlags1 >> 16 & 255) + 1
	}
	s.DataFlags1 = s.DataFlags1&0xffff | count<<16
}
