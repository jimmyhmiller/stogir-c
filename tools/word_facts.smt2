; Look for 32-bit counterexamples to the bit facts in src/lower/vector.loom.
; Every query should return unsat. No signed or no-overflow assumptions.
(set-logic QF_BV)
(define-sort W () (_ BitVec 32))
(define-fun fits ((x W) (must W) (may W)) Bool
  (and (= must (bvand must x)) (= x (bvand x may))))
(declare-const a W)
(declare-const b W)
(declare-const loA W)
(declare-const hiA W)
(declare-const loB W)
(declare-const hiB W)
(assert (fits a loA hiA))
(assert (fits b loB hiB))

; At a known bit in both inputs, comparing the endpoint sums also
; compares the carry into the bit. Unknown input bits stay unknown.
(define-fun sumFits ((x W) (low W) (high W)) Bool
  (let ((unknown (bvor (bvxor loA hiA) (bvxor loB hiB) (bvxor low high))))
    (fits x (bvand low (bvnot unknown)) (bvor low unknown))))
(push)
(assert (not (sumFits (bvadd a b) (bvadd loA loB) (bvadd hiA hiB))))
(check-sat)
(pop)
(push)
(assert (not (sumFits (bvsub a b) (bvsub loA hiB) (bvsub hiA loB))))
(check-sat)
(pop)
(push)
(assert (not (fits (bvxor a b)
  (bvand (bvor loA loB) (bvnot (bvand hiA hiB)))
  (bvand (bvor hiA hiB) (bvnot (bvand loA loB))))))
(check-sat)
(pop)

; The sum of the trailing zero counts bounds the low zeros of a product.
(define-fun lowest ((x W)) W (bvand x (bvneg x)))
(push)
(assert (not (fits (bvmul a b) #x00000000
                   (bvneg (bvmul (lowest hiA) (lowest hiB))))))
(check-sat)
(pop)

; A subset of a word cannot exceed it, even at the unsigned boundary.
(declare-const c W)
(push)
(assert (bvult (bvor a b) (bvand a c)))
(check-sat)
(pop)
(push)
(assert (not (= (bvult (bvand a b) a) (distinct (bvand a b) a))))
(check-sat)
(pop)
(push)
(assert (not (= (bvult (bvadd a b) a) (bvult (bvnot b) a))))
(check-sat)
(pop)
(push)
(assert (not (= (bvsub (bvsub a b) (bvsub a c)) (bvsub c b))))
(check-sat)
(pop)

; After such a shift, the high halfword in a lane may be arbitrary.
(declare-const n W)
(push)
(assert (and (bvuge n #x00000010) (bvult n #x00000020)))
(assert (distinct (bvshl (bvmul a b) n)
                  (bvshl (concat ((_ extract 15 0) c)
                                 (bvmul ((_ extract 15 0) a) ((_ extract 15 0) b))) n)))
(check-sat)
(pop)
