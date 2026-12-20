; Look for 32-bit counterexamples to the bit facts that the front end had for its loops.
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

; A zero-or-one multiplier selects a subset of the other word's bits.
(push)
(assert (= hiB #x00000001))
(assert (not (fits (bvmul a b) #x00000000 hiA)))
(check-sat)
(pop)

; Boundaries between C's predicate values and full-width SIMD masks.
(define-fun bit ((p Bool)) W (ite p #x00000001 #x00000000))
(push)
(assert (bvule b #x00000001))
(assert (distinct (bit (bvult a b)) (bvmul (bit (= a #x00000000)) b)))
(check-sat)
(pop)
(push)
(assert (bvule b #x00000001))
(assert (distinct (bvmul a b) (bvand a (bvneg b))))
(check-sat)
(pop)
(push)
(assert (bvule a #x00000001))
(assert (bvule b #x00000001))
(assert (or (distinct (bvneg (bvmul a b)) (bvand (bvneg a) (bvneg b)))
            (distinct (bvneg (bvand a b)) (bvand (bvneg a) (bvneg b)))
            (distinct (bvneg (bvor a b)) (bvor (bvneg a) (bvneg b)))
            (distinct (bvneg (bvxor a b)) (bvxor (bvneg a) (bvneg b)))))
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

; Unsigned arithmetic only uses bits up to the highest observed bit.
; A low prefix is a mask of the form 2^n - 1, including all ones.
(declare-const prefix W)
(push)
(assert (= (bvand prefix (bvadd prefix #x00000001)) #x00000000))
(define-fun keep ((x W)) W (bvand x prefix))
(assert (or (distinct (keep (bvadd a b)) (keep (bvadd a (keep b))))
            (distinct (keep (bvsub a b)) (keep (bvsub a (keep b))))
            ; The omitted contribution is a times the high part of b.
            (distinct (keep (bvmul a (bvand b (bvnot prefix)))) #x00000000)))
(check-sat)
(pop)

; The comparison mask has one bit for each possible ordering of x and y.
(define-sort Orders () (_ BitVec 3))
(define-fun order ((x W) (y W)) Orders
  (ite (bvult x y) #b001 (ite (= x y) #b010 #b100)))
(define-fun accepts ((m Orders) (x W) (y W)) Bool
  (distinct (bvand m (order x y)) #b000))
(declare-const inner Orders)
(declare-const outer Orders)

; For a comparison gated by equality, substitute the fixed value in
; the second comparison only when its result can affect the expression.
(push)
(assert (or (distinct (and (= a c) (accepts inner a b))
                      (and (= a c) (accepts inner c b)))
            (distinct (or (distinct a c) (accepts inner a b))
                      (or (distinct a c) (accepts inner c b)))))
(check-sat)
(pop)

; When the guard is false, the product is zero. Zero compares less
; than a positive b and equal to b when b is zero. The second case
; cannot have a < b. Check the table and every emitted shortcut.
(define-fun gated () Bool (accepts outer (ite (accepts inner a b) a #x00000000) b))
(define-fun rows ((whenFalse Orders)) Orders
  (bvor (bvand inner outer)
        (ite (= (bvand outer whenFalse) #b000) #b000 (bvnot inner))))
(define-fun positive () Orders (rows #b001))
(define-fun zero () Orders (bvand (rows #b010) #b110))
(define-fun bothZero () Bool (= (bvor a b) #x00000000))
(push)
(assert (distinct gated (accepts (ite (= b #x00000000) zero positive) a b)))
(check-sat)
(pop)
(push)
(assert (or
  (and (= (bvand positive #b110) zero) (distinct gated (accepts positive a b)))
  (and (= positive #b000) (= zero #b110) (distinct gated (= b #x00000000)))
  (and (= positive #b111) (= zero #b000) (distinct gated (distinct b #x00000000)))
  (and (= positive #b000) (= zero #b010) (distinct gated bothZero))
  (and (= positive #b111) (= zero #b100) (= gated bothZero))))
(check-sat)
(pop)

; A shifted word is below a predicate only if the word is below 2^n.
; Check each simplification against the original comparison.
(define-fun orders ((lo W) (hi W) (v W)) Orders
  (bvor (ite (bvult lo v) #b001 #b000)
        (ite (and (bvule lo v) (bvule v hi)) #b010 #b000)
        (ite (bvugt hi v) #b100 #b000)))
(define-fun limit () W (bvshl #x00000001 n))
(define-fun small () Orders (orders #x00000000 (bvsub limit #x00000001) b))
(define-fun large () Orders (orders limit #xffffffff b))
(define-fun shifted () Bool (bvult (bvlshr a n) (bit (accepts inner a b))))
(push)
(assert (bvult n #x00000020))
(assert (or
  (and (= (bvand inner small) #b000) shifted)
  (and (= (bvand inner small) small) (distinct shifted (= (bvlshr a n) #x00000000)))
  (and (= (bvand inner large) #b000) (distinct shifted (accepts inner a b)))))
(check-sat)
(pop)

; Negated predicates can use signed comparison on their full masks.
(push)
(assert (bvule a #x00000001))
(assert (bvule b #x00000001))
(assert (distinct (bvneg (bvand (bvxor a #x00000001) b))
                  (bvneg (bit (bvsgt (bvneg a) (bvneg b))))))
(check-sat)
(pop)

; When the guard is true a and c are equal. Check an arbitrary
; invariant bit pattern, including words wider than a predicate.
(declare-const fixed W)
(push)
(define-fun guard () Bool (= a c))
(assert (=> guard (= b fixed)))
(assert (or (distinct (bvand (bit guard) b)
                      (bvand (bvneg (bit guard)) (bvand fixed #x00000001)))
            (distinct (bvand (bit guard) (bit (accepts inner a b)))
                      (bvand (bvneg (bit guard)) (bit (accepts inner c b))))))
(check-sat)
(pop)

; Unsigned carry and borrow tests and their negations.
(push)
(assert (or (distinct (bvult (bvadd a b) a) (bvugt a (bvnot b)))
            (distinct (bvult (bvadd a b) a) (bvugt b (bvnot a)))
            (distinct (bvult a (bvsub a b)) (bvult a b))))
(check-sat)
(pop)

; The bit at the lowest set position of the boundary and all higher
; bits determine an unsigned ordering. A zero boundary needs no bits.
(define-fun significant ((t W)) W (bvneg (bvand t (bvneg t))))
(define-fun agree ((t W)) Bool (= (bvand a (significant t)) (bvand c (significant t))))
(push)
(assert (or (and (agree b) (distinct (bvult a b) (bvult c b)))
            (and (agree (bvadd b #x00000001)) (distinct (bvule a b) (bvule c b)))))
(check-sat)
(pop)

; Moving a constant across equality works even at unsigned wraparound.
(push)
(assert (or (distinct (= (bvadd a b) c) (= a (bvsub c b)))
            (distinct (= (bvsub a b) c) (= a (bvadd c b)))
            (distinct (= (bvsub b a) c) (= a (bvsub b c)))
            (distinct (= (bvxor a b) c) (= a (bvxor c b)))))
(check-sat)
(pop)

; The shifted XOR vanishes on exactly one aligned interval. The
; difference form represents its intersection with an ordered test.
(push)
(assert (bvult n #x00000020))
(assert (distinct (= (bvlshr (bvxor a b) n) #x00000000)
                  (bvult (bvsub a (bvand b (bvneg limit))) limit)))
(check-sat)
(pop)
(push)
(assert (bvule b c))
(assert (or (distinct (and (bvuge a b) (bvult a c))
                      (bvult (bvsub a b) (bvsub c b)))
            (distinct (bvsub a #x80000000) (bvxor a #x80000000))))
(check-sat)
(pop)

; Sum = OR + AND = XOR + twice AND in unbounded arithmetic.
; The last addend fits in a word if the sign bits cannot both be set.
(push)
(define-fun sum () W (bvadd a b))
(define-fun carry () Bool (bvult sum a))
(assert (or (distinct (bvult sum (bvor a b)) carry)
            (distinct (bvult sum (bvand a b)) carry)
            (and (bvult (bvand a b) #x80000000)
                 (distinct (bvult sum (bvxor a b)) carry))))
(check-sat)
(pop)

; A false equality suppresses the entire other factor. On the true
; path an expression of a equals the same expression of c.
(push)
(assert (=> (= a c) (= b fixed)))
(assert (or (distinct (bvmul (bit (= a c)) b) (bvmul (bit (= a c)) fixed))
            (distinct (and (= a #x00000000) (= b a)) bothZero)
            (distinct (bvsub (bvshl a #x00000001) a) a)))
(check-sat)
(pop)

; Once one factor is a bit, the low bit of the other needs no mask.
(push)
(assert (bvule a #x00000001))
(assert (or (distinct (bvmul a (bvand b #x00000001)) (bvand a b))
            (distinct (bvshl (bvmul a b) n) (bvmul a (bvshl b n)))))
(check-sat)
(pop)

; AND and XOR partition OR. Comparing two parts and testing the third
; for zero gives the same answer for every bit of the entire word.
(push)
(assert (not (and
  (= (= (bvand a b) (bvxor b a)) (= (bvor a b) #x00000000))
  (= (= (bvor a b) (bvxor b a)) (= (bvand a b) #x00000000))
  (= (= (bvor a b) (bvand b a)) (= a b)))))
(check-sat)
(pop)

; Opposite logical shifts of the same distance keep a contiguous mask.
(push)
(assert (bvult n #x00000020))
(assert (or
  (distinct (bvlshr (bvshl a n) n) (bvand a (bvlshr #xffffffff n)))
  (distinct (bvshl (bvlshr a n) n) (bvand a (bvshl #xffffffff n)))))
(check-sat)
(pop)

; A nonzero left shift has only one fixed point, including at bit 31.
(push)
(assert (bvugt n #x00000000))
(assert (bvult n #x00000020))
(assert (distinct a #x00000000))
(assert (= (bvshl a n) a))
(check-sat)
(pop)

; Split OR into two disjoint parts. Subtraction may cancel one addend.
(push)
(assert (or
  (distinct (bvadd (bvxor a b) (bvand b a)) (bvor a b))
  (distinct (bvsub (bvor a b) (bvadd c a)) (bvsub (bvand b (bvnot a)) c))))
(check-sat)
(pop)

; A positive even prefix is made of pairs. A constant XOR or a bit
; forced by OR contributes zero to the XOR reduction of each pair.
(push)
(assert (or
  (distinct (bvxor (bvxor a c) (bvxor b c)) (bvxor a b))
  (distinct (bvxor (bvor a c) (bvor b c)) (bvand (bvxor a b) (bvnot c)))
  (distinct (bvxor (bvand a c) (bvand b c)) (bvand (bvxor a b) c))
  (distinct (bvor (bvand a c) (bvand b c)) (bvand (bvor a b) c))
  (distinct (bvand (bvor a c) (bvor b c)) (bvor (bvand a b) c))))
(check-sat)
(pop)

; Shifts distribute over bitwise reductions in the width of the C word.
(push)
(assert (bvult n #x00000020))
(assert (or
  (distinct (bvshl (bvand a b) n) (bvand (bvshl a n) (bvshl b n)))
  (distinct (bvshl (bvor a b) n) (bvor (bvshl a n) (bvshl b n)))
  (distinct (bvshl (bvxor a b) n) (bvxor (bvshl a n) (bvshl b n)))
  (distinct (bvlshr (bvand a b) n) (bvand (bvlshr a n) (bvlshr b n)))
  (distinct (bvlshr (bvor a b) n) (bvor (bvlshr a n) (bvlshr b n)))
  (distinct (bvlshr (bvxor a b) n) (bvxor (bvlshr a n) (bvlshr b n)))))
(check-sat)
(pop)

; Use all-ones comparison masks directly in additions and subtractions.
(declare-const p Bool)
(declare-const q Bool)
(define-fun full ((v Bool)) W (ite v #xffffffff #x00000000))
(push)
(assert (or
  (distinct (bvadd a (bit p)) (bvsub a (full p)))
  (distinct (bvsub a (bit p)) (bvadd a (full p)))
  (distinct (bvsub (bit p) (bit q)) (bvsub (full q) (full p)))))
(check-sat)
(pop)
