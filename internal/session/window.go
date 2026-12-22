package session

import (
	"github.com/dsc1025/cg-server/internal/character"
	"slices"
)

type Scene struct {
	Map, Floor int32
	Generation uint64
}
type window struct {
	session                  ID
	owner                    character.Key
	scene                    Scene
	object, sequence, cancel int32
	buttons                  []int32
}

func (e *Entry) ChangeScene(scene Scene) { e.scene = scene; e.window = nil }
func (e *Entry) OpenWindow(object, sequence, cancel int32, buttons ...int32) bool {
	if e.phase != Online || e.Closing {
		return false
	}
	if sequence >= 333 && sequence <= 335 {
		if e.shopSerial == ^uint64(0) {
			return false
		}
		e.shopSerial++
	}
	e.window = &window{e.ID, e.owner, e.scene, object, sequence, cancel, slices.Clone(buttons)}
	return true
}
func (e *Entry) ShopSerial() uint64 { return e.shopSerial }
func (e *Entry) CloseWindow()       { e.window = nil }
func (e *Entry) HasWindow(object, sequence int32) bool {
	w := e.window
	return w != nil && !e.Closing && e.ID == w.session && e.Owns(w.owner) && e.scene == w.scene && object == w.object && sequence == w.sequence
}
func (e *Entry) Confirm(object, sequence, button int32) bool {
	w := e.window
	if !e.HasWindow(object, sequence) {
		return false
	}
	if button == w.cancel {
		e.window = nil
		return false
	}
	if !slices.Contains(w.buttons, button) {
		return false
	}
	e.window = nil
	return true
}
