package session

import "github.com/dsc1025/cg-server/internal/character"

type Phase uint8

const (
	Connected Phase = iota
	Authenticating
	Selecting
	Listing
	Creating
	Deleting
	Loading
	Online
	Saving
	Closed
)

type State struct {
	scene               Scene
	window              *window
	Clock               Monitor
	Closing, Suppressed bool
	phase               Phase
	account             character.AccountID
	owner               character.Key
	disconnected        bool
	Flags               uint32
}

func (e *Entry) Phase() Phase { return e.phase }
func (e *Entry) BeginAuth(account character.AccountID) bool {
	if e.phase != Connected || e.Busy || e.Upstream || account == "" {
		return false
	}
	e.account = account
	e.phase = Authenticating
	return true
}
func (t *Table) Authenticated(id ID, success bool) bool {
	e := t.Find(id)
	if e == nil || e.phase != Authenticating {
		return false
	}
	if success {
		e.phase = Selecting
	} else {
		e.account = ""
		e.phase = Connected
	}
	return true
}
func (e *Entry) List() bool {
	if e.phase != Selecting {
		return false
	}
	e.phase = Listing
	return true
}
func (t *Table) Listed(id ID) bool {
	e := t.Find(id)
	if e == nil || e.phase != Listing {
		return false
	}
	e.phase = Selecting
	return true
}
func (e *Entry) Select(reg int32) bool {
	if e.phase != Selecting {
		return false
	}
	e.owner = character.Key{Account: e.account, Registration: reg}
	e.phase = Loading
	return true
}
func (t *Table) Loaded(id ID, key character.Key, ok bool) bool {
	e := t.Find(id)
	if e == nil || e.phase != Loading || e.owner != key {
		return false
	}
	if ok {
		e.phase = Online
	} else {
		e.phase = Selecting
		e.owner = character.Key{}
	}
	return true
}
func (e *Entry) Owns(key character.Key) bool { return e.phase == Online && key == e.owner }
func (e *Entry) Owner() character.Key        { return e.owner }
func (e *Entry) Logout() bool {
	if e.phase != Online {
		return false
	}
	e.CloseWindow()
	e.phase = Saving
	return true
}
func (t *Table) Disconnect(id ID, drop bool) bool {
	e := t.Find(id)
	if e == nil || e.disconnected {
		return false
	}
	e.disconnected = true
	if e.phase == Online || e.phase == Saving {
		if drop {
			e.MarkDrop(&e.Flags)
		}
		e.CloseWindow()
		e.phase = Saving
		return true
	}
	return t.Release(id)
}
func (t *Table) Saved(id ID, key character.Key, success bool) bool {
	e := t.Find(id)
	if e == nil || e.phase != Saving || e.owner != key || !success {
		return false
	}
	e.owner = character.Key{}
	e.Flags = 0
	e.Clock = Monitor{}
	e.Suppressed = false
	e.phase = Selecting
	if e.disconnected {
		return t.Release(id)
	}
	return true
}

func (e *Entry) Locked(account string) bool {
	return string(e.account) == account && (e.phase == Loading || e.phase == Online || e.phase == Saving)
}

func (e *Entry) BeginCreate() bool {
	if e.phase != Selecting {
		return false
	}
	e.phase = Creating
	return true
}
func (t *Table) Created(id ID) bool {
	e := t.Find(id)
	if e == nil || e.phase != Creating {
		return false
	}
	e.phase = Selecting
	return true
}

func (e *Entry) BeginDelete(k character.Key) bool {
	if e.phase != Selecting || e.account != k.Account || e.Closing {
		return false
	}
	e.phase = Deleting
	return true
}
func (t *Table) Deleted(id ID) bool {
	e := t.Find(id)
	if e == nil || e.phase != Deleting {
		return false
	}
	e.phase = Selecting
	return true
}
