; The maths intrinsics that become calls to the C library, modf's two
; values among them.
; llvm_fcmp_* return int and llvm_select_* take bool.
; msvc_extra_args: /wd4244
declare double @llvm.atan2.f64(double, double)
declare { double, double } @llvm.modf.f64(double)

define dso_local i32 @main() #0 {
entry:
  %x = alloca double, align 8
  store volatile double 8.250000e+00, ptr %x, align 8
  %0 = load volatile double, ptr %x, align 8
  %pair = call { double, double } @llvm.modf.f64(double %0)
  %frac = extractvalue { double, double } %pair, 0
  %whole = extractvalue { double, double } %pair, 1
  %angle = call double @llvm.atan2.f64(double 0.000000e+00, double %0)
  %a = fcmp oeq double %frac, 2.500000e-01
  %b = fcmp oeq double %whole, 8.000000e+00
  %c = fcmp oeq double %angle, 0.000000e+00
  %ab = and i1 %a, %b
  %abc = and i1 %ab, %c
  %r = select i1 %abc, i32 6, i32 1
  ret i32 %r
}

attributes #0 = { noinline nounwind optnone }
