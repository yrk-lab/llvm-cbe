//===-- CTargetMachine.cpp - TargetMachine for the C backend ----*- C++ -*-===//
//
//                     The LLVM Compiler Infrastructure
//
// This file is distributed under the University of Illinois Open Source
// License. See LICENSE.TXT for details.
//
//===----------------------------------------------------------------------===//
//
// This file implements the TargetMachine that is used by the C backend.
//
//===----------------------------------------------------------------------===//

#include "CTargetMachine.h"
#include "CBackend.h"
#include "llvm/CodeGen/LibcallLoweringInfo.h"
#include "llvm/CodeGen/TargetPassConfig.h"
#include "llvm/Transforms/Utils.h"

namespace llvm {

bool CTargetMachine::addPassesToEmitFile(PassManagerBase &PM,
                                         raw_pwrite_stream &Out,
                                         raw_pwrite_stream *DwoOut,
                                         CodeGenFileType FileType,
                                         bool DisableVerify,
                                         MachineModuleInfoWrapperPass *MMI) {

  if (FileType != CodeGenFileType::AssemblyFile)
    return true;

  PM.add(new TargetPassConfig(*this, PM));
  PM.add(createGCLoweringPass());

  // Thread-local variables, with -emulated-tls
  PM.add(createLowerEmuTLSPass());
  PM.add(createEmulatedTLSPass());

  // Remove exception handling with LowerInvokePass. This would be done with
  // TargetPassConfig if TargetPassConfig supported TargetMachines that aren't
  // LLVMTargetMachines.
  PM.add(createLowerInvokePass());
  PM.add(createUnreachableBlockEliminationPass());

  // Lower atomic operations to libcalls
  PM.add(createAtomicExpandLegacyPass());

  // Lower vector operations into shuffle sequences
  PM.add(createExpandReductionsPass());

  PM.add(new llvm_cbe::CWriter(Out));
  return false;
}

const TargetSubtargetInfo *
CTargetMachine::getSubtargetImpl(const Function &) const {
  return &SubtargetInfo;
}

bool CTargetSubtargetInfo::enableAtomicExpand() const { return true; }

void CTargetSubtargetInfo::initLibcallLoweringInfo(
    LibcallLoweringInfo &Info) const {
  // LLVM lets each triple say which of these it has: the C compiler's
  // library has them, whatever the triple
#define ATOMIC(OP, NAME)                                                       \
  Info.setLibcallImpl(RTLIB::OP##_1, RTLIB::impl___atomic_##NAME##_1);         \
  Info.setLibcallImpl(RTLIB::OP##_2, RTLIB::impl___atomic_##NAME##_2);         \
  Info.setLibcallImpl(RTLIB::OP##_4, RTLIB::impl___atomic_##NAME##_4);         \
  Info.setLibcallImpl(RTLIB::OP##_8, RTLIB::impl___atomic_##NAME##_8)
  ATOMIC(ATOMIC_LOAD, load);
  ATOMIC(ATOMIC_STORE, store);
  ATOMIC(ATOMIC_EXCHANGE, exchange);
  ATOMIC(ATOMIC_COMPARE_EXCHANGE, compare_exchange);
  ATOMIC(ATOMIC_FETCH_ADD, fetch_add);
  ATOMIC(ATOMIC_FETCH_SUB, fetch_sub);
  ATOMIC(ATOMIC_FETCH_AND, fetch_and);
  ATOMIC(ATOMIC_FETCH_OR, fetch_or);
  ATOMIC(ATOMIC_FETCH_XOR, fetch_xor);
  ATOMIC(ATOMIC_FETCH_NAND, fetch_nand);
#undef ATOMIC
  Info.setLibcallImpl(RTLIB::ATOMIC_LOAD, RTLIB::impl___atomic_load);
  Info.setLibcallImpl(RTLIB::ATOMIC_STORE, RTLIB::impl___atomic_store);
  Info.setLibcallImpl(RTLIB::ATOMIC_EXCHANGE, RTLIB::impl___atomic_exchange);
  Info.setLibcallImpl(RTLIB::ATOMIC_COMPARE_EXCHANGE,
                      RTLIB::impl___atomic_compare_exchange);
}

const TargetLowering *CTargetSubtargetInfo::getTargetLowering() const {
  return &Lowering;
}

} // namespace llvm
