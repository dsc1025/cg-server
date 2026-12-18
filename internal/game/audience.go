package game

import "github.com/dsc1025/cg-server/internal/session"

type Scope uint8

const (
	Personal Scope = iota
	Nearby
	Team
	Guild
	Map
	Global
	Battle
)

type Recipient struct {
	ID                  session.ID
	Scene               session.Scene
	X, Y                int32
	Team, Guild, Battle int32
}
type Audience struct {
	Scope       Scope
	Source      Recipient
	Target      session.ID
	ExcludeSelf bool
	Radius      int32
}

func (a Audience) Includes(r Recipient) bool {
	s := a.Source
	if a.ExcludeSelf && s.ID == r.ID {
		return false
	}
	switch a.Scope {
	case Personal:
		return r.ID == a.Target
	case Nearby:
		dx, dy, d := int64(s.X)-int64(r.X), int64(s.Y)-int64(r.Y), int64(a.Radius)
		return r.Scene == s.Scene && dx >= -d && dx <= d && dy >= -d && dy <= d
	case Team:
		return s.Team >= 0 && s.Team == r.Team
	case Guild:
		return s.Guild >= 0 && s.Guild == r.Guild
	case Map:
		return s.Scene == r.Scene
	case Global:
		return true
	case Battle:
		return s.Battle >= 0 && s.Battle == r.Battle
	}
	return false
}
