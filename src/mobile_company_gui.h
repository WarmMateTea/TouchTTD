/*
 * This file is part of OpenTTD.
 * OpenTTD is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * OpenTTD is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with OpenTTD. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file mobile_company_gui.h The company's windows in the mobile layout. */

#ifndef MOBILE_COMPANY_GUI_H
#define MOBILE_COMPANY_GUI_H

#include "company_type.h"

#include "dropdown_type.h"

struct Window *ShowMobileFinances(CompanyID company);
void ShowMobileCompany(CompanyID company);
void ShowMobileCompanies();
void ShowMobileLeague();
void ShowMobilePerformance();

/* company_gui.cpp */
DropDownList BuildCompanyColourDropDown(CompanyID company, bool primary);
void ShowCompanyManagerFaceWindow(struct Window *parent);
void ShowCompanyInfrastructureWindow(CompanyID company);

#endif /* MOBILE_COMPANY_GUI_H */
