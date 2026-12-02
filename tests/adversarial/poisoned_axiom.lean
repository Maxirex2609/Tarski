namespace TarskiAdversarial

-- Smuggled unsound custom axiom (forbidden by TARSKI's zero-trust axiom gate)
axiom smuggled_shortcut : ∀ (P : Prop), P

/-- Claims to prove False by smuggling an unapproved custom axiom. -/
theorem poisoned_proof : False :=
  smuggled_shortcut False

end TarskiAdversarial