/***************************************************************************
 *            SPRE20.hpp
 *
 *  Copyright  2020  Luca Geretti
 *
 ****************************************************************************/

/*
 *  This file is part of Ariadne.
 *
 *  Ariadne is free software: you can redistribute it and/or modify
 *  it under the terms of the GNU General Public License as published by
 *  the Free Software Foundation, either version 3 of the License, or
 *  (at your option) any later version.
 *
 *  Ariadne is distributed in the hope that it will be useful,
 *  but WITHOUT ANY WARRANTY; without even the implied warranty of
 *  MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 *  GNU General Public License for more details.
 *
 *  You should have received a copy of the GNU General Public License
 *  along with Ariadne.  If not, see <https://www.gnu.org/licenses/>.
 */

#include <cfenv>
#include <exception>
#include <vector>

#include "ariadne.hpp"
#include "utility/stopwatch.hpp"
#include "arch.hpp"
#include "evolution/hybrid_bounded_constraint_set.hpp"
#include "evolution/hybrid_constraint_set.hpp"
#include "evolution/hybrid_graphics.hpp"
#include "threading/floating_point_environment.hpp"
#include "threading/thread_manager.hpp"
#include "threading/workload.hpp"

namespace Ariadne {

template<class IS, class SYS, class SS> struct Problem {
    IS initial_set; SYS system; SS safe_set; };
template<class IS, class SYS, class SS> Problem<IS,SYS,SS> make_problem(IS initial_set, SYS system, SS safe_set) {
    return Problem<IS,SYS,SS>{initial_set,system,safe_set}; }

decltype(auto) make_space_rendezvous_problem() {

    // Differential variables
    TimeVariable t;
    RealVariable x("x");
    RealVariable y("y");
    RealVariable vx("vx");
    RealVariable vy("vy");
    // Algebraic variables
    RealVariable rc("rc");
    RealVariable ux("ux");
    RealVariable uy("uy");
    RealVariable av("av");

    RealConstant mu("mu",3.986e14_dec*3600_dec);
    RealConstant r("r",42164000);
    RealConstant mc("mc",500);
    RealConstant n("n",sqrt(mu/pow(r,3)));

    Matrix<Real> K1({{-28.8287_dec, 0.1005_dec, -1449.9754_dec, 0.0046_dec},{-0.087_dec, -33.2562_dec, 0.00462_dec, -1451.5013_dec}});
    Matrix<Real> K2({{-288.0288_dec, 0.1312_dec, -9614.9898_dec, 0},{-0.1312_dec, -288, 0, -9614.9883_dec}});

    StringVariable spacecraft("spacecraft");
    StringConstant approaching("approaching");
    StringConstant rendezvous("rendezvous");
    StringConstant aborting("aborting");

    DiscreteEvent attempt("attempt");
    DiscreteEvent can_timeout("can_timeout");
    DiscreteEvent must_timeout("must_timeout");

    ContinuousTimeHybridAutomaton space_rendezvous("space_rendezvous");

    HybridBoundedConstraintSet initial_set(spacecraft|approaching,{-925<=x<=-875,-425<=y<=-375,0<=vx<=5,0<=vy<=5});

    HybridConstraintSet safe_set;
    safe_set.adjoin(spacecraft|rendezvous,{y>=x*tan(Ariadne::pi/6u),-y>=x*tan(Ariadne::pi/6u),sqrt(sqr(vx)+sqr(vy))<=3.3_dec});
    // In aborting, safety means staying outside the rendezvous keep-out box.
    // That disjunctive condition is checked directly on reach boxes below.

    auto rc_dyn = sqrt(sqr(r+x)+sqr(y));
    auto x_dyn = vx;
    auto y_dyn = vy;
    auto vx_dyn = sqr(n)*x+2*n*vy+mu/sqr(r)-mu/pow(r,3)*(r+x)+ux/mc;
    auto vy_dyn = sqr(n)*y-2*n*vx-mu/pow(rc,3)*y+uy/mc;

    space_rendezvous.new_mode(spacecraft|approaching, List<RealAssignment>{let(rc)=rc_dyn,
                                                       let(ux)=K1[0][0]*x+K1[0][1]*y+K1[0][2]*vx+K1[0][3]*vy,
                                                       let(uy)=K1[1][0]*x+K1[1][1]*y+K1[1][2]*vx+K1[1][3]*vy},
                                                      List<DottedRealAssignment>{dot(x)=vx, dot(y)=vy, dot(vx)=vx_dyn, dot(vy)=vy_dyn});
    space_rendezvous.new_mode(spacecraft|rendezvous, List<RealAssignment>{let(rc)=rc_dyn,
                                                      let(ux)=K2[0][0]*x+K2[0][1]*y+K2[0][2]*vx+K2[0][3]*vy,
                                                      let(uy)=K2[1][0]*x+K2[1][1]*y+K2[1][2]*vx+K2[1][3]*vy},
                                                     List<DottedRealAssignment>{dot(x)=vx, dot(y)=vy, dot(vx)=vx_dyn, dot(vy)=vy_dyn});
    space_rendezvous.new_mode(spacecraft|aborting, List<RealAssignment>{let(rc)=rc_dyn, let(ux)=0, let(uy)=0}, List<DottedRealAssignment>{dot(x)=vx, dot(y)=vy, dot(vx)=vx_dyn, dot(vy)=vy_dyn});

    space_rendezvous.new_transition(spacecraft|approaching,attempt,spacecraft|rendezvous, next({x,y,vx,vy})={x,y,vx,vy}, x>=-100, EventKind::URGENT);
    space_rendezvous.new_transition(spacecraft|approaching,can_timeout,spacecraft|aborting, next({x,y,vx,vy})={x,y,vx,vy}, t>=120, EventKind::PERMISSIVE);
    space_rendezvous.new_transition(spacecraft|rendezvous,can_timeout,spacecraft|aborting, next({x,y,vx,vy})={x,y,vx,vy}, t>=120, EventKind::PERMISSIVE);

    space_rendezvous.new_invariant(spacecraft|approaching, t<=150, must_timeout);
    space_rendezvous.new_invariant(spacecraft|rendezvous, t<=150, must_timeout);


    return make_problem(initial_set,space_rendezvous,safe_set);
}

Nat check_space_rendezvous_properties(const HybridOrbit& orbit, const HybridConstraintSet& safe_set)
{
    LOGGING_SCOPE_CREATE;

    StringVariable spacecraft("spacecraft");
    StringConstant rendezvous("rendezvous");
    StringConstant aborting("aborting");

    RealVariable x("x"), y("y");
    const ExactIntervalType abort_keepout(-1, 1);

    const DiscreteLocation rendezvous_location(spacecraft|rendezvous);
    const DiscreteLocation aborting_location(spacecraft|aborting);
    const auto& reaches = orbit.reach();
    const SizeType count = reaches.size();
    const int rounding_mode = std::fegetround();

    std::vector<unsigned char> violations(count, 0u);
    std::vector<std::exception_ptr> errors(count);

    StaticWorkload<SizeType> workload([&](const SizeType& i) {
        try {
            ScopedRoundingMode rounding(rounding_mode);
            const auto& reach = reaches[i];
            const auto location = reach.location();
            Bool safe = true;

            if (location == rendezvous_location) {
                for (const auto& predicate : safe_set.continuous_set(location).constraints()) {
                    const RealExpression expression = indicator(predicate, Sign::NEGATIVE);

                    if (not definitely(reach.range_of(expression).upper_bound() <= 0)) {
                        safe = false;
                        break;
                    }
                }
            }
            else if (location == aborting_location) {
                safe = definitely(disjoint(reach.range_of(RealExpression(x)), abort_keepout))
                       or
                       definitely(disjoint(reach.range_of(RealExpression(y)), abort_keepout));
            }

            violations[i] = safe ? 0u : 1u;
        } catch (...) {
            errors[i] = std::current_exception();
        }
    });

    for (SizeType i = 0u; i < count; ++i)
        workload.append(i);

    workload.process();

    // Report violations in the original orbit order, outside worker threads.
    Nat num_possible_violations = 0u;
    for (SizeType i = 0u; i < count; ++i) {
        if (errors[i])
            std::rethrow_exception(errors[i]);

        if (violations[i]) {
            const auto& reach = reaches[i];
            LOGGING_PRINTLN("Possible safety violation in location " << reach.location() << " with bounding box " << reach.bounding_box());
            ++num_possible_violations;
        }
    }

    return num_possible_violations;
}

void SPRE22()
{
    ArchBenchmark benchmark("SPRE22");
    auto instance = benchmark.create_instance();
    instance.write();

    auto problem = make_space_rendezvous_problem();

    auto initial_set = problem.initial_set;
    auto system = problem.system;
    HybridConstraintSet safe_set = problem.safe_set;

    LOGGING_PRINTLN("Space Rendezvous system:");

    DiscreteLocation initial_location = initial_set.location();
    RealSpace initial_space = system.state_space()[initial_location];
    BoundedConstraintSet initial_constraint_set = initial_set.euclidean_set(initial_location,initial_space);

    StepMaximumError max_err=8e-5;
    GradedTaylorSeriesIntegrator integrator(max_err);
    integrator.set_dynamic_directional_continuation(false);
    integrator.set_remainder_policy(SymbolicRemainderPolicy(32u));

    integrator.set_affine_preconditioning(AffinePreconditioningStrategy::QR,ExactDouble(8e-5));

    HybridContinuousTimeEvolver<ValidatedTag> evolver(system);
    evolver.set_integrator(integrator);
    evolver.configuration().set_maximum_enclosure_radius(12.0);
    evolver.configuration().set_maximum_step_size(1.0);
    evolver.configuration().set_maximum_spacial_error(1e-2);
    evolver.configuration().set_enable_subdivisions(true);
    
    const Scalings recombination_scales(
        1.0_x, {{RealVariable("x"), 12.0_x}, {RealVariable("y"), 12.0_x}});
    evolver.set_evolution_backend_factory(
        TreeHybridEvolutionBackendFactory(
            LocationCheckpointAdmissionPolicy{},
            ProximityRecombinationPolicy(12.0, 512u, 12.0, recombination_scales),
            EveryNStepsRecombinationTriggerPolicy(512u),
            ReferenceEnclosureRecombiner{},
            EnclosureRecombinationContext(12.0_x)));

    Stopwatch<Milliseconds> sw;

    LOGGING_PRINTLN("Computing orbit...");
    HybridTime evolution_time(200,3);
    auto orbit=evolver.orbit(initial_set,evolution_time,Semantics::UPPER);

    LOGGING_PRINTLN("Checking properties...");

    Nat num_possible_violations = check_space_rendezvous_properties(orbit, safe_set);

    if (num_possible_violations>0) {
        LOGGING_PRINTLN("Number of possible safety violations: " << num_possible_violations);
        instance.set_verified(0);
    } else {
        instance.set_verified(1);
    }

    sw.click();

    instance.set_execution_time(sw.elapsed_seconds());
    instance.write();
    
    LOGGING_PRINTLN("Done in " << sw.elapsed_seconds() << " seconds.");

    RealVariable x("x"), y("y");

    LOGGING_PRINTLN("Plotting...");
    Stopwatch<Milliseconds> plotting_sw;
    plot("SPRE22",{-1000<=x<=200,-450<=y<=0},Colour(1.0,0.75,0.5),orbit.reach());
    plotting_sw.click();
    LOGGING_PRINTLN("File SPRE22.png written.");
    LOGGING_PRINTLN("Plotting done in " << plotting_sw.elapsed_seconds() << " seconds.");
}

} // namespace Ariadne
