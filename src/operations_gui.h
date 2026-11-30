/*
 * This file is part of OpenTTD.
 * OpenTTD is free software; you can redistribute it and/or modify it under the terms of the GNU General Public License as published by the Free Software Foundation, version 2.
 * OpenTTD is distributed in the hope that it will be useful, but WITHOUT ANY WARRANTY; without even the implied warranty of MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 * See the GNU General Public License for more details. You should have received a copy of the GNU General Public License along with OpenTTD. If not, see <https://www.gnu.org/licenses/old-licenses/gpl-2.0>.
 */

/** @file ui_theme.h Indexed palette roles for the modern interface. */

/** @file operations_gui.h Entry points for the modern operations centre. */

#ifndef OPERATIONS_GUI_H
#define OPERATIONS_GUI_H

#include "order_type.h"

unsigned GetPendingTransportLineAlerts(OrderListID line);

void ResetOperations();
void RefreshOperations();
void ShowOperationsCentre();
void ShowOperationsAlerts();

#endif /* OPERATIONS_GUI_H */
