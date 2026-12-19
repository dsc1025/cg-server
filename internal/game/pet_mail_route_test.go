package game

import (
	"github.com/dsc1025/cg-server/internal/character"
	"testing"
)

func TestPetMailRoute(t *testing.T) {
	for _, tc := range []struct {
		sum    int32
		limits [3]int
	}{{90, [3]int{40, 70, 90}}, {91, [3]int{35, 65, 85}}, {95, [3]int{25, 50, 75}}, {100, [3]int{15, 35, 65}}, {105, [3]int{10, 30, 60}}} {
		p := &character.Pet{}
		p.Bonus[0] = tc.sum
		p.Fields[45] = 50 + (tc.sum-50)<<6
		for _, maximum := range []int{63, 64} {
			for i, threshold := range tc.limits {
				if PetMailRoute(p, maximum, threshold-1) != int32(i) || PetMailRoute(p, maximum, threshold) != int32(i+1) {
					t.Fatal(tc, maximum, i)
				}
			}
		}
	}
}
