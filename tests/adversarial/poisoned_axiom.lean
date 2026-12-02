namespace TarskiAdversarial

/-- Unsound custom axiom smuggled into the proof cone. -/
axiom smuggled_cheat_axiom : False

/-- Claims to prove 1 + 1 = 3 using the forbidden custom axiom. -/
theorem poisoned_proof : 1 + 1 = 3 :=
  False.elim smuggled_cheat_axiom

end TarskiAdversarial
