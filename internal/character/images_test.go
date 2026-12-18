package character

import "testing"

func TestWorldWeaponImage(t *testing.T) {
	for i, id := range []int32{100003, 100000, 100005, 100004, 100001, 100002} {
		if weaponImage(100002, int32(i)) != id {
			t.Fatal(i)
		}
	}
}
