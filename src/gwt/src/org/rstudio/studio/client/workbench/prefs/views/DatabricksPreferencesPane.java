/*
 * DatabricksPreferencesPane.java
 *
 * Copyright (C) 2023 by Posit Software, PBC
 *
 * Unless you have received this program directly from Posit Software pursuant
 * to the terms of a commercial license agreement with Posit Software, then
 * this program is licensed to you under the terms of version 3 of the
 * GNU Affero General Public License. This program is distributed WITHOUT
 * ANY EXPRESS OR IMPLIED WARRANTY, INCLUDING THOSE OF NON-INFRINGEMENT,
 * MERCHANTABILITY OR FITNESS FOR A PARTICULAR PURPOSE. Please refer to the
 * AGPL (http://www.gnu.org/licenses/agpl-3.0.txt) for more details.
 *
 */

package org.rstudio.studio.client.workbench.prefs.views;

import com.google.gwt.core.client.GWT;
import com.google.gwt.resources.client.ClientBundle;
import com.google.gwt.resources.client.ImageResource;
import com.google.gwt.user.client.ui.CheckBox;
import com.google.gwt.user.client.ui.Label;
import com.google.inject.Inject;
import org.rstudio.core.client.prefs.RestartRequirement;
import org.rstudio.core.client.resources.ImageResource2x;
import org.rstudio.studio.client.workbench.model.Session;
import org.rstudio.studio.client.workbench.prefs.PrefsConstants;
import org.rstudio.studio.client.workbench.prefs.model.UserPrefs;

public class DatabricksPreferencesPane extends PreferencesPane
{
    @Inject
    public DatabricksPreferencesPane(Session session,
                                     UserPrefs prefs)
    {
        session_ = session;
        prefs_ = prefs;

        cbDatabricksEnabled_ = checkboxPref(prefs_.databricksPaneEnabled(), false);
        initialDatabricksEnabled_ = prefs_.databricksPaneEnabled().getValue();
    }

    @Override
    public RestartRequirement onApply(UserPrefs prefs)
    {
        RestartRequirement restartRequirement = super.onApply(prefs);

        Boolean enabled = cbDatabricksEnabled_.getValue();
        if (initialDatabricksEnabled_ != enabled)
        {
            prefs_.databricksPaneEnabled().setGlobalValue(enabled);
            restartRequirement.setUiReloadRequired(true);
        }

        return restartRequirement;
    }

    @Override
    public ImageResource getIcon()
    {
        return new ImageResource2x(RES.iconDatabricks2x());
    }

    @Override
    public String getName()
    {
        return "Databricks";
    }

    private void initDisplay()
    {
        add(headerLabel(constants_.databricksPreferencesTitle()));

        if (!session_.getSessionInfo().getDatabricksEnabled())
        {
            add(new Label(constants_.databricksAdminDisabledLabel()));
        }
        else
        {
            add(cbDatabricksEnabled_);
        }
    }

    @Override
    protected void initialize(UserPrefs prefs)
    {
        initDisplay();
    }

    public interface Resources extends ClientBundle
    {
        @Source("iconDatabricks_2x.png")
        ImageResource iconDatabricks2x();
    }

    private static Resources RES = GWT.create(Resources.class);

    private boolean initialDatabricksEnabled_;
    private final Session session_;
    private final UserPrefs prefs_;
    private final static PrefsConstants constants_ = GWT.create(PrefsConstants.class);
    private final CheckBox cbDatabricksEnabled_;
}
