package org.rstudio.studio.client.application.ui.impl;

import org.rstudio.core.client.command.AppCommand;
import org.rstudio.studio.client.RStudioGinjector;
import org.rstudio.studio.client.application.events.DummyFireEvents;
import org.rstudio.studio.client.application.model.ActiveSession;
import org.rstudio.studio.client.application.model.DummyApplicationServerOperations;
import org.rstudio.studio.client.common.DummyGlobalDisplay;
import org.rstudio.studio.client.server.ServerRequestCallback;
import org.rstudio.studio.client.widget.MockDynamicPopupMenuCallback;
import org.rstudio.studio.client.workbench.commands.DummyCommands;
import org.rstudio.studio.client.workbench.model.SessionInfo;

import com.google.gwt.core.client.GWT;
import com.google.gwt.core.client.JsArray;
import com.google.gwt.core.client.JsArrayUtils;
import com.google.gwt.core.client.JsonUtils;
import com.google.gwt.json.client.JSONObject;
import com.google.gwt.json.client.JSONString;
import com.google.gwt.junit.client.GWTTestCase;
import com.google.gwt.resources.client.ImageResource;
import com.google.gwt.safehtml.shared.SafeUri;

public class SessionsPopupMenuTests extends GWTTestCase
{
    @Override
    public String getModuleName()
    {
        return "org.rstudio.studio.RStudioTests";
    }

    public void testSessionPopupMenuAddSessions()
    {
        DummyFireEvents eventBus = new DummyFireEvents();
        DummyGlobalDisplay globalDisplay = new DummyGlobalDisplay();
        MockDummyCommands commands = new MockDummyCommands();
        JsArray<ActiveSession> responseArray = JsArrayUtils.readOnlyJsArray(new ActiveSession[]
        {getRStudioSession(), getVSCodeSession()});

        JSONObject dummyJson = new JSONObject();
        dummyJson.put("launcher_session", new JSONString("false"));
        SessionInfo dummySessionInfo = (SessionInfo) JsonUtils.safeEval(dummyJson.toString());
        RStudioGinjector.INSTANCE.getSession().setSessionInfo(dummySessionInfo);

        MockServer server = new MockServer(responseArray);
        SessionsPopupMenu menu = new SessionsPopupMenu(server, eventBus, globalDisplay, commands);
        MockDynamicPopupMenuCallback menuCallback = new MockDynamicPopupMenuCallback();
        menu.getDynamicPopupMenu(menuCallback);
        // 2 session menu items in addition to the "Rename current session" item
        assertTrue(menuCallback._menu.getItemCount() == 3);
    }

    private static ActiveSession getRStudioSession()
    {
        JSONObject sessionJson = new JSONObject();
        sessionJson.put("url", new JSONString(GWT.getModuleBaseURL()));
        sessionJson.put("display_name", new JSONString("RStudio Pro Session"));
        sessionJson.put("executing", new JSONString("false"));
        sessionJson.put("running", new JSONString("true"));
        sessionJson.put("activity_state", new JSONString("running"));
        sessionJson.put("last_used", new JSONString("1666375764252"));
        sessionJson.put("r_version", new JSONString("4.2.1"));
        sessionJson.put("working_dir", new JSONString("~"));
        sessionJson.put("workbench", new JSONString("RStudio"));

        return (ActiveSession) JsonUtils.safeEval(sessionJson.toString());
    }

    private static ActiveSession getVSCodeSession()
    {
        JSONObject sessionJson = new JSONObject();
        sessionJson.put("url", new JSONString(""));
        sessionJson.put("display_name", new JSONString("VS Code Session"));
        sessionJson.put("activity_state", new JSONString("running"));
        sessionJson.put("workbench", new JSONString("VS Code"));

        return (ActiveSession) JsonUtils.safeEval(sessionJson.toString());
    }

    private class MockServer extends DummyApplicationServerOperations
    {
        public MockServer(JsArray<ActiveSession> activeSessions)
        {
            _activeSessions = activeSessions;
        }

        @Override
        public void getActiveSessions(String hostPageUrl,
                ServerRequestCallback<JsArray<ActiveSession>> callback)
        {
            callback.onResponseReceived(_activeSessions);
        }

        private JsArray<ActiveSession> _activeSessions;

    }  

    private class DummySafeUri implements SafeUri
    {

        @Override
        public String asString()
        {

            return "";
        }

    }

    private class DummyImageResource implements ImageResource
    {

        @Override
        public String getName()
        {

            return null;
        }

        @Override
        public int getHeight()
        {

            return 0;
        }

        @Override
        public int getLeft()
        {

            return 0;
        }

        @Override
        public SafeUri getSafeUri()
        {
            DummySafeUri uri = new DummySafeUri();
            return uri;
        }

        @Override
        public int getTop()
        {

            return 0;
        }

        @Deprecated
        @Override
        public String getURL()
        {

            return null;
        }

        @Override
        public int getWidth()
        {

            return 0;
        }

        @Override
        public boolean isAnimated()
        {

            return false;
        }

    }

    private class MockDummyCommands extends DummyCommands
    {

        @Override
        public AppCommand quitSession()
        {
            DummyImageResource res = new DummyImageResource();
            AppCommand dummyCommand = new AppCommand();
            dummyCommand.setImageResource(res);
            return dummyCommand;
        }

    }

}
