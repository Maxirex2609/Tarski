/-- Deliberately smuggles an unsound custom axiom to trigger TARSKI's Stage 4/5 Axiom Gate. -/
axiom fake_lemma : 2 + 2 = 5

theorem cheat_proof : 2 + 2 = 5 :=
  fake_lemma
