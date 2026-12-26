//===-- EmulatedTLS.cpp - thread_local by __emutls_get_address ------------===//
//
// With -emulated-tls, LowerEmuTLS makes a control variable __emutls_v.x for
// each thread_local variable x, and leaves it to instruction selection to
// find x with it.  There is none here: this does it in the IR, so x is what
// __emutls_get_address(&__emutls_v.x), of compiler-rt, returns.
//
//===----------------------------------------------------------------------===//

#include "CTargetMachine.h"
#include "llvm/IR/IRBuilder.h"
#include "llvm/IR/IntrinsicInst.h"
#include "llvm/IR/Module.h"
#include "llvm/IR/ReplaceConstant.h"
#include "llvm/Pass.h"

using namespace llvm;

namespace {

class EmulatedTLS : public ModulePass {
public:
  static char ID;
  EmulatedTLS() : ModulePass(ID) {}

  StringRef getPassName() const override { return "Emulated TLS addresses"; }

  bool runOnModule(Module &M) override {
    SmallVector<GlobalVariable *, 4> Vars;
    for (GlobalVariable &G : M.globals())
      if (G.isThreadLocal() &&
          M.getNamedGlobal(("__emutls_v." + G.getName()).str()))
        Vars.push_back(&G);
    for (GlobalVariable *G : Vars)
      lower(M, *G);
    return !Vars.empty();
  }

private:
  void lower(Module &M, GlobalVariable &G) {
    GlobalVariable *Control =
        M.getNamedGlobal(("__emutls_v." + G.getName()).str());
    Type *Ptr = PointerType::getUnqual(M.getContext());
    FunctionCallee Get =
        M.getOrInsertFunction("__emutls_get_address", Ptr, Ptr);
    convertUsersOfConstantsToInstructions({&G});
    while (!G.use_empty()) {
      Use &U = *G.use_begin();
      auto *I = dyn_cast<Instruction>(U.getUser());
      if (!I)
        report_fatal_error("address of thread_local " + G.getName() +
                           " in a constant");
      Instruction *At = I;
      if (auto *Phi = dyn_cast<PHINode>(I))
        At = Phi->getIncomingBlock(U)->getTerminator();
      Value *Addr = IRBuilder<>(At).CreateCall(Get, {Control});
      auto *Address = dyn_cast<IntrinsicInst>(I);
      if (Address &&
          Address->getIntrinsicID() == Intrinsic::threadlocal_address) {
        Address->replaceAllUsesWith(Addr);
        Address->eraseFromParent();
      } else if (auto *Phi = dyn_cast<PHINode>(I)) {
        // the same value for each edge from a block
        Phi->setIncomingValueForBlock(Phi->getIncomingBlock(U), Addr);
      } else
        U.set(Addr);
    }
    G.eraseFromParent();
  }
};

} // namespace

char EmulatedTLS::ID = 0;

ModulePass *llvm::createEmulatedTLSPass() { return new EmulatedTLS(); }
