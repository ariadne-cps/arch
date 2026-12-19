/***************************************************************************
 *            CVDP23.hpp
 *
 *  Copyright  2025  Luca Geretti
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

#include <limits>

#include "arch.hpp"

using namespace Ariadne;

void CVDP23()
{
    ArchBenchmark benchmark("CVDP23");

    RealVariable x1("x1"), y1("y1"), x2("x2"), y2("y2"), b("b");

    LabelledFigure fig(Axes2d(-2.5, x1, 2.5, -4.05, y1, 4.05));

    LOGGING_PRINTLN("Coupled van der Pol Oscillator system:")

    RealConstant mu("mu",1.0_dec);
    OrdinaryDifferentialAlgebraicEquation dynamics({dot(x1)=y1, dot(y1)=mu*(1-sqr(x1))*y1+b*(x2-x1)-x1, dot(x2)=y2, dot(y2)=mu*(1-sqr(x2))*y2-b*(x2-x1)-x2, dot(b)=0});

    StepMaximumError max_err = 1e-7;
    GradedTaylorSeriesIntegrator integrator(max_err);
    // Preserve the fixed spatial and temporal orders of the former QR solver.
    integrator.set_maximum_spacial_order(5);
    integrator.set_minimum_spacial_order(5);
    integrator.set_maximum_temporal_order(5);
    integrator.set_minimum_temporal_order(5);
    integrator.set_affine_preconditioning(AffinePreconditioningStrategy::QR, integrator.step_maximum_error());

    ContinuousTimeEvolver<ValidatedTag> evolver(dynamics, integrator);
    evolver.configuration().set_maximum_enclosure_radius(0.08);
    evolver.configuration().set_maximum_step_size(0.02);
    evolver.configuration().set_maximum_spacial_error(2e-6);
    evolver.configuration().set_enable_subdivisions(false);


    RealVariablesBox initial_set({1.25_dec<=x1<=1.55_dec,2.35_dec<=y1<=2.45_dec,1.25_dec<=x2<=1.55_dec,2.35_dec<=y2<=2.45_dec,1<=b<=3});

    const Rational horizon(7);
    Real evolution_time(horizon);

    Stopwatch<Milliseconds> sw;

    LOGGING_PRINTLN_AT(1,"Computing orbit...");
    LOGGING_RUN_AT(1,auto orbit = evolver.orbit(initial_set, evolution_time, Semantics::UPPER));

    LOGGING_PRINTLN_AT(1,"Checking properties...");

    const STLFormula specification = G(predicate(RealExpression(y1) < 2.75_dec) &&
                                       predicate(RealExpression(y2) < 2.75_dec), {0, horizon});
    const auto run = orbit.history().get<ContinuousTimeEvolver<ValidatedTag>::EvolutionRun>();
    // Check every outer path of the original evolution, without a witness search.
    const STLSignalFamilyMonitorOptions options{std::numeric_limits<SizeType>::max(), 0u, 0u};
    const auto verified = run ? A(specification, *run, horizon, Rational(0), options)
                              : ValidatedKleenean(LogicalValue::INDETERMINATE);
    sw.click();
    if (!definitely(verified)) LOGGING_PRINTLN_AT(1,"STL specification not proved: " << verified);
    LOGGING_PRINTLN("Done in " << sw.elapsed_seconds() << " seconds.");

    auto instance = benchmark.create_instance();
    if (definitely(verified)) instance.set_verified(1).set_execution_time(sw.elapsed_seconds());
    instance.write();

    fig << fill_colour(orange);
    LOGGING_RUN_AT(2,fig.draw(orbit.reach()));

    LOGGING_PRINTLN("Plotting...");
    LOGGING_RUN_AT(2,fig.write(benchmark.name().c_str()));
    LOGGING_PRINTLN("File " << benchmark.name() << ".png written.");
}
